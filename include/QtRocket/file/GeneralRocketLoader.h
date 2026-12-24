#pragma once

#include <cstddef>
#include <filesystem>
#include <functional>
#include <optional>
#include <vector>

#include "QtRocket/file/DocumentLoadingContext.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

/// Loads a design file: the public entry of the file subsystem (OpenRocket's
/// file/GeneralRocketLoader). It finds out what a file is, unpacks a gzip stream or a zip
/// archive, chooses where the attachments of the design come from and hands the document to
/// OpenRocketLoader, or to RockSimLoader for a RockSim design (.rkt). A load gives a new
/// OpenRocketDocument and the warnings of the load (LoadedDocument), or the Error that says why
/// there is none.
///
/// THE ENVIRONMENT. The loader is made with a DocumentLoadingContext in which the caller has
/// set what it has (Java takes all of it from the application's global objects):
/// - a motor finder (required): a DatabaseMotorFinder over the motor database, used during a
///   load only;
/// - a preference store (required): the simulations of every document this loader returns
///   keep it and go on reading and writing it, so IT MUST OUTLIVE THOSE DOCUMENTS. It also
///   gives the default material of a component whose element names none;
/// - the application's materials, the component presets and the registry of simulation
///   extensions (each may be missing; DocumentLoadingContext says what a load makes of that),
///   used during a load only: a component holds a copy of its material and shares its preset,
///   and an extension does not refer to the registry that made it.
/// The loader keeps a copy of the context; for every load it copies that again and sets the
/// document, the file version, the attachment factory and the design's directory itself
/// (whatever the caller set for these four is not used). A document that was returned needs
/// neither the loader nor anything of the environment but the preference store, nor the file
/// it came from: the bytes of an archive are shared by its attachments.
///
/// WHAT A FILE IS, as OpenRocket decides it, byte for byte (loadStep1() and loadRocket()):
/// - fewer than 10 bytes: "Unsupported or corrupt file.";
/// - the bytes 1f 8b first: a gzip stream, which is unpacked as java.util.zip.GZIPInputStream
///   reads it (gzipInflatePrefix()): the data of all its members, one after the other, and
///   whatever follows the last member is not looked at;
/// - the bytes "PK" first: a zip archive, read from its local headers as
///   java.util.zip.ZipInputStream reads it (not from its central directory). An archive
///   without a first entry is "Unsupported or corrupt file.". When the name of the first
///   entry ends in ".ork", ".rkt" or ".cdx1", the ASCII letters in either case, that entry is
///   the document. Otherwise (not OpenRocket's, see the deviations) the first later entry
///   whose name ends in ".ork" is, and an archive without one is "Unsupported or corrupt
///   file.". "Ends in" is Java's `.*\.[oO][rR][kK]$` on the whole name: what stands before the
///   extension must not have a line terminator in it;
/// - anything else is the document itself.
/// The document, unpacked, is then looked at again: fewer than 10 bytes are "Unsupported or
/// corrupt file."; "<openrocket" anywhere in its first 300 bytes makes it an OpenRocket
/// document (found by Java's matcher, which starts over at a byte that does not fit without
/// trying that byte as a first one, so "<<openrocket" is not found); "<RockSimDoc" as its first
/// 11 bytes makes it a RockSim document, read by RockSimLoader (so a RockSim document behind an
/// XML declaration or a byte order mark is "Unsupported or corrupt file.", as in OpenRocket);
/// "<RASAeroDoc" as its first 11 bytes makes it a document of RASAero, which QtRocket does not
/// read; everything else is "Unsupported or corrupt file.". So a document whose root
/// element starts after byte 300, one in UTF-16 and one with a prefixed root
/// (<or:openrocket>) are not recognised, a gzip stream in a gzip stream or in an archive is
/// not unpacked twice, and a document whose root is <openrocketx> is read (and gives "Unknown
/// element openrocketx, ignoring." and the empty rocket). Of a gzip stream of several members
/// whose first member holds less than 300 bytes only those are looked at (Java's first read
/// of such a stream gets no more): a document that is split so that its first member holds
/// fewer than 10 bytes, or not the whole "<openrocket", is "Unsupported or corrupt file.".
///
/// THE ATTACHMENTS (decal images, embedded thrust curves): from an archive they are its
/// entries, found by their exact name, a leading slash included (ZipFileAttachmentFactory),
/// also when the archive was given as bytes. For a plain or gzip document they are files
/// (FileSystemAttachmentFactory): beside the design for load(file) and in the base directory
/// of load(bytes). A file is asked for only by a relative name that stays inside the design's
/// directory (decision D8 of 2026-10-14, the rule of the lookup tables below): a decal of
/// another name, "/datafiles/textures/x.jpg" or "../x.png", is ignored with a warning
/// (AppearanceHandler), an embedded thrust curve is then missing (MotorHandler), and a
/// document read from bytes without a base directory reads no file at all. Nothing is read
/// before an attachment is asked for its bytes. (OpenRocket's loader
/// made for a jar URL, GeneralRocketLoader(URL), is load(bytes) with the bytes of that file:
/// the entries of an archive, and files without a base directory otherwise.)
///
/// THE LOOKUP TABLES a simulation names by a file (a CSV file of drag or stability values)
/// are read from the design's directory only, which is the directory of the file for
/// load(file) and the base directory for load(bytes), an archive included: by a relative name
/// that stays inside it. Any other name, and every name of a design that was loaded from
/// bytes without a base directory, is not read and gives a warning (CsvLookupHandler, "Which
/// file a design may read"). The current directory of the process plays no part.
///
/// AFTER THE DOCUMENT IS READ, in OpenRocket's order: the steps of OpenRocketLoader (stage
/// activeness, the simulations' modification ids, the storage options, documentLoaded() of
/// the extensions, the undo history cleared) or of RockSimLoader (no file, the undo history
/// cleared, the file type ROCKSIM), then the document's materials are collected
/// from the components (OpenRocketDocument::reloadDocumentMaterials()), then the rocket is
/// updated (Rocket::enableEvents(): the events were on all along). The document that is
/// returned
/// - has no file (OpenRocketDocument::getFile()) and is not saved (isSaved()), unless the
///   file changed nothing at all (no <rocket>, or nothing in it): whoever opened the file
///   calls setFile() and setSaved(true), as OpenRocket's file actions do;
/// - has an undo history of one state, the loaded one, with nothing to undo or redo;
/// - has the storage options of a design file: OPENROCKET, not explicitly set, and saving the
///   simulated data when a simulation came with stored data; a RockSim design has the file type
///   ROCKSIM (RockSimLoader), and no simulation, motor or flight configuration.
///
/// FAILURES. A failed load returns no document. The texts are OpenRocket's:
/// - "Exception loading file: <file> , <reason>", ErrorCode::IO: the file cannot be opened or
///   read, or is larger than the file bound. The reason is QtRocket's own text (Java: the
///   operating system's);
/// - "Unsupported or corrupt file.", ErrorCode::UNSUPPORTED_FORMAT: see above;
/// - "Malformed XML in input.", ErrorCode::PARSE: the document is not well-formed XML;
/// - "I/O error: <name>", ErrorCode::IO: the document names an encoding that is not read;
/// - "Exception loading stream: <message>", ErrorCode::INVALID_ARGUMENT: a handler or setter
///   refused a value that fails the load in OpenRocket too, <message> being the message of
///   Java's exception ("Invalid UUID string: x", "Attempted to set the configuration to an
///   error id. Not Allowed!", a RockSim <Xb> that is no number: 'For input string: "abc"'). The
///   message can be empty, and the text is then the prefix alone;
/// - "Exception loading stream: Base file for FileSystemAttachmentFactory is not a directory",
///   ErrorCode::INVALID_ARGUMENT: load(bytes, baseDirectory) of a plain or gzip document with a
///   base directory that is none (it does not exist, or is a file). It is found before the
///   document is read, as in Java, and never for an archive, which has its own attachments;
/// - a gzip stream or an archive that is damaged, ErrorCode::PARSE, as OpenRocket meets the
///   damage while it reads the stream through its buffers:
///   - when it asks for the first 300 bytes of the document: "Exception loading stream:
///     <reason>". That is damage in the header of a gzip stream ("Unsupported compression
///     method", "Corrupt GZIP header"), damage before 300 bytes of the document could be
///     unpacked ("Unexpected end of ZLIB input stream"), every failure of an archive entry of
///     less than 300 bytes ("invalid entry CRC (expected 0x... but got 0x...)"), and damage on
///     the way to a later entry of an archive ("encrypted ZIP entry not supported" and the
///     other texts of ZipInputStream). Not the check sum and length behind the data of a gzip
///     stream, however short the document: Java's first read does not get that far;
///   - further on, in a stream whose first 300 bytes are not a document's: "Unsupported or
///     corrupt file.", the damage unseen;
///   - further on in an OpenRocket or RockSim document:
///     - the data of a gzip stream, or of an archive entry (its data descriptor included),
///       ends too early: "Malformed XML in input.", whatever could be unpacked. Java's XML
///       parser takes the end of such a stream for the end of its input, and the bytes that
///       the failing read had gathered before never reach it;
///     - a gzip stream ends inside the check sum and length behind its data, or in a later
///       member: to Java's parser the document ends there and nothing is lost, so the
///       document loads when it is complete, and is "Malformed XML in input." when not;
///     - a gzip stream whose check sum or length is wrong: the document is read first, and
///       its failure is the load's when it has one; a document that loads is "I/O error:
///       Corrupt GZIP trailer";
///     - any other damage (deflate data that is none, a wrong check sum or size of an archive
///       entry, a stored entry that is cut short): "I/O error: <reason>".
/// - a document beyond the document bound, ErrorCode::IO: "Exception loading stream: Input
///   exceeds maximum size of <n> bytes";
/// - a RASAero document, ErrorCode::UNSUPPORTED_FORMAT: "RASAero design files are not
///   supported.";
/// - a document type declaration with declarations of its own (an internal subset) or with
///   an external subset (a SYSTEM or PUBLIC identifier), ErrorCode::UNSUPPORTED_FORMAT with
///   XmlScanner's text. OpenRocket reads the former, and for the latter tries to read the file
///   the declaration names.
/// What a failed load leaves changed outside the document it discards: a stepper method that
/// a <simulationsteppermethod> element named is written to the preference store when the
/// element is read, as in OpenRocket; the flight data types a stored branch named stay in
/// FlightDataType's registry of the process; and the motor finder and the attachments were
/// asked. Nothing else is touched.
///
/// BOUNDS (not OpenRocket's, which has none): a design file may have kMaxFileBytes bytes and
/// the unpacked document kMaxDocumentBytes. An archive entry whose header says that it holds
/// more than the document bound is refused before anything is unpacked; a gzip stream, and an
/// entry that does not say or that holds more than it says, is given up at the bound, where
/// the unpacking stops. No memory is taken for a number a file merely states. An attachment
/// keeps Java's limit (Attachment::kMaxAttachmentBytes).
///
/// What a document may ask for is bounded too (decision U6 of tier 9; the constants of
/// DocumentConfig, where each says what it bounds and why): 1000 components of the rocket,
/// of which 100 stages, booster sets and pod sets, 1000 flight configurations, 10000
/// simulations, 10000 levels of one wind model, 1000 decal images, beside the
/// bounds of the handlers (10000 for one count, 100000 component instances over all flight
/// configurations, 100 levels of nesting). What is beyond a bound is ignored with a warning of
/// its own, and the load goes on. These bounds end the growth of a load's time and memory
/// with the square or the cube of what a file holds; they do not make every load short. What
/// they leave, and only the document bound ends: the bound on the wind levels holds for each
/// simulation by itself, so that a document of 330 simulations with 10000 levels each (250 MB
/// of XML, 9 MB as a gzip stream) loads in 22 s and takes 6.5 GB, about 2 kB a level; the
/// stored rows of flight data are not counted at all; and every element that sets a value on
/// a component is a change of the rocket that every flight configuration answers, whose
/// number the file's size alone limits (see DocumentConfig::kMaxInstances for what one
/// costs). And THE WARNINGS of a load are bounded: the set that is
/// returned keeps the first DocumentConfig::kMaxWarnings (1000) warnings of the load; when one
/// more would be added it gets one last warning, "The file gave more than 1000 warnings; the
/// further ones were dropped." (LoaderWarnings::tooManyWarnings()), and every later one is
/// dropped. The set keeps that capacity in the caller's hands (MessageSet::setCapacity(); see
/// LoadedDocument for what follows for a caller who adds to it).
/// The stored warnings of each simulation's flight data are bounded in the same way, by
/// themselves (FlightDataHandler). The texts of all these warnings are in LoaderWarnings.
///
/// Deviations from OpenRocket:
/// - An object made with the environment and asked any number of times, each load with a new
///   document (Java: one loader object per file, which holds the document and the warnings;
///   the document is the Result's, with the warnings, in a LoadedDocument). Java's fileName
///   argument, which the loader of this format does not read, is gone.
/// - The zip archive whose first entry is not a design: OpenRocket returns the empty rocket
///   without any message (a later save would then write an empty design over the file). Here
///   the first later entry named *.ork is the document (an archive OpenRocket 13.05 wrote has
///   "decals/" first), and an archive without one is "Unsupported or corrupt file.".
/// - An archive given as bytes has its attachments (Java: a NullPointerException for a zip
///   read from a stream without a file).
/// - A gzip stream or an archive entry is unpacked whole before the document is looked at
///   (Java reads a stream through buffers), and the rules above say how Java would have met
///   its damage. They are Java's outcome for every stream of the tests and of the probes but
///   in these points, in all of which the load fails on both sides:
///   - with damage that gives "I/O error: <reason>" or, for a stream that ends too early,
///     "Malformed XML in input." nothing of the document is read, where Java's handlers have
///     read the part before the damage and may fail first, with their own text;
///   - a document that is not well-formed is "Malformed XML in input." also behind a wrong
///     check sum of a gzip stream, where Java, for a document that merely ends too early,
///     reports the check sum;
///   - a stream that ends too early in its data loads in OpenRocket in the one case that the
///     document was complete before the read in which the end is met (its length would have
///     to fall on the edge of a buffer); here it never loads;
///   - a stored entry with a wrong check sum, which Java refuses together with its last block
///     of up to 8192 bytes ("Exception loading stream: invalid entry CRC ..." for a design of
///     that size), is judged by the rule of the 300 bytes;
///   - what Java's first read sees of a gzip stream whose first members hold nothing depends
///     on the pieces its inflater delivers; here members without data are passed over;
///   - a reason that Java takes from zlib ("invalid block type", "invalid distance too far
///     back") is "invalid deflate data in GZIP stream" or "... in ZIP entry", and where
///     Java's exception has no message (a header, a check sum or a data descriptor that is
///     cut off: "Exception loading stream: null") the reason is "Unexpected end of GZIP data"
///     or "Unexpected end of ZIP data".
/// - RASAero documents are not read (out of QtRocket's scope, decision U-M8-2).
/// - The bounds above, those on the warnings included.
/// - A number of a simulation's conditions, and a delay or an altitude of an ignition, a
///   motor, a deployment or a separation, is applied only when it lies in the range a
///   simulation holds it to (decision U9 of tier 9; the table SimulationInputRanges::kTable),
///   as it is applied only when it is finite; otherwise a warning says so and the value stays
///   what it was. OpenRocket applies every number. A simulation that loaded therefore passes
///   Simulation::validateInputs() but for two things the file does not decide: the values
///   its options start from, which are those of the preference store of the load (a time
///   step of 0 there is one no simulation takes), and the numbers of its extensions, which
///   are taken as the file has them.
/// - A lookup table is read from a file inside the design's directory only (see above;
///   OpenRocket reads any path a design names, a relative one against the current directory
///   of the process).
/// - So are the attachments of a plain or gzip document, the decal images and the embedded
///   thrust curves (see above; decision D8 of 2026-10-14). OpenRocket reads any path a decal
///   names, and every attachment of a document read from a stream from the current directory
///   of the process.
/// - A <preset> element whose preset is not found is kept on its component, for a save to
///   write back (RocketComponent::getUnresolvedPreset(); OpenRocket forgets it).
/// - What the environment must hold is checked when the loader is made: a context without a
///   motor finder or without a preference store is a BugError (Java: its globals are there).
/// - There is no catch-all: nothing here turns a BugError or another exception into an Error.
///   No file can make the loader throw one; an environment that breaks its contract can.
/// - RocketLoader, AbstractRocketLoader and RocketLoadException are not ported as classes
///   (see OpenRocketLoader): the failure of a load is the Error of the Result.
class GeneralRocketLoader final
{
public:
    /// The most bytes a design document may have once it is unpacked: 256 MiB.
    static constexpr std::size_t kMaxDocumentBytes = std::size_t{256} * 1024 * 1024;

    /// The most bytes a design file may have, the attachments of an archive included: 1 GiB.
    static constexpr std::size_t kMaxFileBytes = std::size_t{1024} * 1024 * 1024;

    /// What a load may take and who watches it. An application leaves this alone; the tests
    /// of the bounds lower them, so that they need no file of 256 MiB.
    struct Options
    {
        /// The most bytes of the unpacked document.
        std::size_t maxDocumentBytes{kMaxDocumentBytes};
        /// The most bytes of the file load(file) reads.
        std::size_t maxFileBytes{kMaxFileBytes};
        /// Called with the context of a load when the loader has set it up (the new, empty
        /// document, the attachment factory, the design's directory) and has unpacked the
        /// file, before it looks at the document and reads it: for who wants to hear the
        /// events of a load (Java's document is a field of the loader from its construction)
        /// or to see what the handlers are given. It is not called for a file that is refused
        /// before that (too short, a stream that cannot be unpacked, beyond a bound). The
        /// listeners it connects stay with the document.
        std::function<void(const DocumentLoadingContext&)> beforeReading;
    };

    /// A loader that loads with @p environment (see the class comment), of which it keeps a
    /// copy.
    /// @throws BugError when @p environment has no motor finder or no preference store
    explicit GeneralRocketLoader(const DocumentLoadingContext& environment);

    /// The same with @p options.
    GeneralRocketLoader(DocumentLoadingContext environment, Options options);

    /// Loads the design file @p file (load()). Its attachments are the file's entries when it
    /// is an archive and the files of its directory otherwise, and the design's directory of
    /// the context is that directory.
    [[nodiscard]] Result<LoadedDocument> load(const std::filesystem::path& file) const;

    /// Loads the design that @p bytes, the contents of a design file, hold (load(InputStream,
    /// String)). Its attachments are the entries of @p bytes when they are an archive, and
    /// otherwise the files of @p baseDirectory, or none when there is none (a factory of files
    /// named against the current directory, which the handlers ask for nothing: see THE
    /// ATTACHMENTS); @p baseDirectory is also the design's directory of the context.
    /// For bytes that are no archive a @p baseDirectory that is given must be a directory: the
    /// load fails otherwise, as OpenRocket's does (see FAILURES).
    /// The bytes are taken over: an archive is kept by the attachments of the document.
    [[nodiscard]] Result<LoadedDocument> load(
        std::vector<std::byte>                      bytes,
        const std::optional<std::filesystem::path>& baseDirectory = std::nullopt) const;

private:
    /// Loads the design @p bytes hold: the attachments of a document that is no archive are
    /// the files of @p attachmentDirectory, and @p designDirectory goes into the context.
    [[nodiscard]] Result<LoadedDocument> loadBytes(
        std::vector<std::byte>                      bytes,
        const std::optional<std::filesystem::path>& attachmentDirectory,
        std::optional<std::filesystem::path>        designDirectory) const;

    DocumentLoadingContext m_environment;
    Options                m_options;
};

}  // namespace QtRocket

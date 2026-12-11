#pragma once

#include <filesystem>
#include <iosfwd>
#include <span>
#include <string>
#include <vector>

#include "QtRocket/util/Error.h"
#include "QtRocket/util/Strings.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket
{

class CADataBranch;
class CADataType;
class CADomainDataType;
class CAParameters;
class FlightDataBranch;
class FlightDataType;
class Preferences;
class Simulation;
class Unit;

/// Writes one branch of flight data, or the data of a component analysis' parameter sweep, as
/// comma-separated values (OpenRocket's file/CSVExport; the component analysis overload is
/// described at the end of this comment).
///
/// The flight data overload writes one branch of flight data. The output is what OpenRocket
/// writes, byte for byte, for the same branch and options (tests/data/csv holds OpenRocket's own
/// files of the examples' stored data; tools/openrocket-goldens/README.md says how they are made):
/// - with the simulation comments, a comment line with the simulation's name and a suffix for
///   its status (getStatus(): " (Up to date)", " (Data loaded from a file)", " (Out of date)",
///   " (Imported data)", " (Not simulated yet)", none for CANT_RUN and ABORTED), then "<rows>
///   data points written for <fields> variables.", then either "No simulation data
///   available." (a simulation without simulated data; nothing more of these comments) or,
///   when the simulation's warning set is not empty, "Simulation warnings:" and a line
///   "  <warning>" (Message::toString()) for each warning, in the set's order;
/// - with both the simulation and the field comments, a line holding the comment starter alone;
/// - with the field comments, a comment line with "<name> (<unit>)" for each field, separated
///   by the field separator (a dimensionless field's unit is Unit::noUnit()'s zero-width space,
///   U+200B);
/// - a line per row of the branch with the value of each field in its unit (Unit::toUnit()),
///   written by Strings::doubleToString() with the decimal places and the exponential notation
///   of the options, separated by the field separator;
/// - with the event comments, a comment line "Event <TYPE> occurred at t=<time> seconds" for
///   every event of the branch (the type as FlightEvent's name(), the time through
///   Strings::doubleToString()), a SIM_WARN event followed by ": <warning>": before the first
///   row whose time is at or after the event's, the events after the last row at the end, and
///   every event before the first row when the branch has no TIME column. The events are taken
///   in the order of Java's FlightEvent.compareTo() (a stable sort): by time, then those without
///   a source, then by stage number, the higher first, then by the type's ordinal.
/// A comment line is the comment starter, a space and the text. Every line ends with '\n'.
///
/// Rows are written as they are made, one at a time, so that a branch of a million rows needs
/// no copy of the text in memory.
///
/// The text of the warnings, which may hold values (an angle of attack), is formatted with the
/// process's default units, as OpenRocket formats it with the user's.
///
/// Deviations from OpenRocket:
/// - Every line ends with '\n' on every platform (Java's println() ends a line with the
///   platform's separator, "\r\n" on Windows), so that a file is the same everywhere. Write to a
///   binary stream: a std::ofstream opened in text mode turns '\n' into "\r\n" on Windows. The
///   overload that takes a path opens its file in binary mode.
/// - Events are ordered by a comparator of this class that resolves the source of a detached
///   event (an event read from a file, which knows its source by id only, see FlightEvent) in
///   the simulation's rocket (Simulation::getRocket(), RocketComponent::findComponent()), so
///   that the event has the stage number its source has there, as Java's event, which points to
///   that component, has. FlightEvent::compareTo() sees only the pointer and would sort such an
///   event as one without a source (58 of the 73 branches stored in the examples would come out
///   in another order). A source id the rocket no longer holds (the component was removed after
///   the load) counts as no source; Java asks the removed component for its stage there, which
///   fails for most components.
/// - The warning of a SIM_WARN event is the one the simulation's warning set holds now
///   (FlightData::findWarning()), as Java's event holds the very object the set holds; for an
///   event whose warning the set does not have (a branch of another simulation), the event's own
///   copy.
/// - A field the branch has no column for is ErrorCode::INVALID_ARGUMENT, found before anything
///   is written. Java writes the comments and then fails with a NullPointerException at the
///   first row (and does not fail for a branch without rows).
/// - A stream that fails is ErrorCode::IO, and the export stops at the first row it could not
///   write (Java's PrintWriter swallows the IOException and only remembers it, checkError()).
/// - The caller's stream is flushed and left open (Java's writer.close() closes the
///   OutputStream it was given); the overload that takes a path closes its file.
/// - Every text (the name, the warnings, the field names and units, the separator and the
///   comment starter) is written as valid UTF-8: a malformed sequence becomes U+FFFD
///   (Strings::toValidUtf8()), as Java's UTF-8 decoder made the String in the first place.
/// - fields and units of different lengths, and a null field or unit, are a BugError (Java: the
///   IllegalArgumentException with the same message, and a NullPointerException).
/// - A negative number of decimal places counts as 0 (Strings::doubleToString()); Java's
///   Formatter throws an UnknownFormatConversionException at the first value that is not 0, NaN
///   or infinite. (More than the dialog's 15 decimal places are written as Java writes them.)
///
/// The component analysis overload (Java: exportCSV(OutputStream, CAParameters, CADataBranch,
/// CADomainDataType, CADataType[], Map<CADataType, List<RocketComponent>>, Unit[], ...), the
/// export of the component analysis dialog's Plot / Export tab) writes what a parameter sweep
/// (CAParameterSweep) gave: a domain type (the swept parameter, CADomainDataType) and fields, each
/// a type of the analysis (CADataType) with the components chosen for it and the unit its values
/// are written in. The output is what OpenRocket writes, byte for byte, for the same branch,
/// parameters, choices and options (tools/openrocket-probes/component-analysis-csv):
/// - with the analysis comments (ComponentAnalysisOptions::analysisComments), a comment line of
///   items each followed by the field separator but the last: "Parameters:"; then for each of
///   the wind direction, the angle of attack, the Mach number and the roll rate of the parameters
///   (CAParameters) that is not the domain type, its label ("Wind direction:", "Angle of
///   attack:", "Mach:", "Roll rate:") and its value: Unit::toStringUnit() in the parameters' unit
///   for it ("6" and U+00B0, "0.300 " and U+200B, "N/A" for NaN), or, when the parameters have
///   no unit for it (null, as they start), Java's Double.toString()
///   (Strings::javaDoubleToString(): "0.0", "0.10471975511965977", "NaN"); then "Active
///   stages:" and the name of every active stage of the parameters' selected configuration
///   (FlightConfiguration::getActiveStages()); then
///   "Flight configuration:" and the configuration's name (FlightConfiguration::getName() with the
///   Preferences given): "# Parameters:,Wind direction:,0.10471975511965977,Angle of
///   attack:,0.0,Roll rate:,0.0,Active stages:,Sustainer,Flight configuration:,[C6-5]". Then
///   "<rows> data points written for <columns> variables.", the branch's getLength() and the
///   number of components written (those of every field);
/// - with the field descriptions (ComponentAnalysisOptions::fieldDescriptions), a comment line
///   with the domain type's name, the field separator, and "<type name> (<component name>)
///   (<unit>)" for every component of every field in order ("Total CD (A simple model rocket)
///   (" U+200B ")"): the names of the types without their HTML (Strings::removeHtmlTags(): "CN"
///   and U+03B1), a component's name as it is (commas, quotes and HTML included, as every name of
///   these comments). The separator follows every component of a field but the last field, and
///   separates the components of the last field, as in Java: when the last field has no
///   component, the line ends with a separator, and a line without components ends with the one
///   after the domain type's name;
/// - a line per row of the branch: the domain value as it is, in SI units without conversion
///   (radians for the wind direction and the angle of attack, rad/s for the roll rate, while the
///   dialog shows degrees: OpenRocket's behaviour, kept), then the field separator, then the value
///   of every component of every field in the field's unit (Unit::toUnit()), separated by the
///   field separator; every number written by Strings::doubleToString() with the decimal places
///   and the exponential notation of the options. A branch without a column of the domain type
///   gives as many rows as its getLength() and no domain value, nor its separator.
/// A comment line is the comment starter, a space and the text; every line ends with '\n'.
///
/// Components: a field's components are given by id (the analyses keep ids, never pointers: an
/// undo replaces every component) and their names are those the rocket of the parameters'
/// selected configuration gives them at the export (Rocket::findComponent()). OpenRocket bug 132
/// (its core part): a chosen component the branch has no column for (a component of a stage that
/// is not active, of a type the analysis has no values of for it, or removed from the design), or
/// that the rocket no longer holds, is left out, as if it had not been chosen: no description, no
/// column, not counted among the variables; and a field none of whose chosen components is left is
/// left out as a whole, as the dialog exports no type without components (CAExportPanel), while a
/// field given without components is written as Java writes it (the separators above). Java
/// throws a NullPointerException at the first such component (CSVExport.java:233,
/// values.replaceAll() of the null its getClone() gave), after the comments and the field
/// descriptions were written.
///
/// Deviations of the component analysis overload from OpenRocket, besides bug 132:
/// - '\n' line ends on every platform, the caller's stream flushed and left open, ErrorCode::IO
///   for a stream that fails (the export stops there), a file opened in binary mode, valid UTF-8
///   (the names, the separator and the comment starter) and a negative number of decimal places
///   counted as 0, as in the flight data overload.
/// - The components are ids, looked up in the rocket (see above): a component the branch has a
///   column for but the rocket no longer holds (removed after the sweep) is left out, where Java
///   writes the removed component's name and values.
/// - The fields, the components and the units are spans of the same length (Java: arrays and a
///   map from the type to its components). Fields and units of different lengths, fields and
///   components of different lengths (Java: the IllegalArgumentExceptions with the same messages),
///   a null field or unit (Java: a NullPointerException), and a type given twice (which Java's
///   map cannot hold: its size then differs from the fields') are BugErrors, raised before
///   anything is written.
class CsvExport
{
public:
    /// The options of OpenRocket's export dialog (SimulationExportPanel and CsvOptionPanel),
    /// with the dialog's defaults.
    struct Options
    {
        /// Written between two fields (the dialog offers ",", ";", a space and a tab).
        std::string fieldSeparator{","};
        /// The decimals of each value (the dialog allows 0 to 15); a negative number counts as 0
        /// (a deviation, see the class comment).
        int decimalPlaces{Strings::kDefaultDecimalPlaces};
        /// Whether a value below 0.001 or from 10000 up is written as mantissa + "e" +
        /// exponent ("1.234e-5").
        bool exponentialNotation{true};
        /// What starts a comment line (the dialog offers "#", "%" and ";").
        std::string commentStarter{"#"};
        /// Whether to write the simulation comments (name, status, size, warnings).
        bool simulationComments{true};
        /// Whether to write the line with the field names and units.
        bool fieldComments{true};
        /// Whether to write the flight events.
        bool eventComments{true};
    };

    /// The options of OpenRocket's component analysis export (CAExportPanel and its
    /// CsvOptionPanel), with the dialog's defaults; the first four as in Options.
    struct ComponentAnalysisOptions
    {
        /// Written between two fields (the dialog offers ",", ";", a space and a tab).
        std::string fieldSeparator{","};
        /// The decimals of each value (the dialog allows 0 to 15); a negative number counts as 0.
        int decimalPlaces{Strings::kDefaultDecimalPlaces};
        /// Whether a value below 0.001 or from 10000 up is written as mantissa + "e" + exponent.
        bool exponentialNotation{true};
        /// What starts a comment line (the dialog offers "#", "%" and ";").
        std::string commentStarter{"#"};
        /// Whether to write the analysis comments, the parameters and the size ("Include
        /// component analysis description").
        bool analysisComments{true};
        /// Whether to write the line with the field descriptions ("Include field descriptions").
        bool fieldDescriptions{true};
    };

    /// Writes @p branch to @p stream: for each row, the value of each of @p fields in the unit
    /// at the same position of @p units, in that order, as the class comment says. The branch
    /// is one of the data of @p simulation, whose name, status and warnings are written and
    /// whose rocket names the sources of the events; the status is worked out by getStatus(),
    /// which is why the simulation is not const (as in Java). Fails with
    /// ErrorCode::INVALID_ARGUMENT, before anything is written, when @p branch has no column for
    /// a field, and with ErrorCode::IO when the stream fails (it is in a failed state then, and
    /// holds what was written before), also when the stream throws on failure
    /// (std::ios::exceptions()): the exception does not leave the call.
    /// @throws BugError when @p fields and @p units differ in length or hold a null pointer
    [[nodiscard]] static Result<void> exportCsv(std::ostream& stream, Simulation& simulation,
                                                const FlightDataBranch&                branch,
                                                std::span<const FlightDataType* const> fields,
                                                std::span<const Unit* const>           units,
                                                const Options&                         options);

    /// The same into the file @p path, opened in binary mode and replaced. A field the branch
    /// does not have fails before the file is opened. Fails with ErrorCode::IO when the file
    /// cannot be opened or written; a file that could be opened then holds what was written
    /// before the failure.
    /// @throws BugError as the stream overload
    [[nodiscard]] static Result<void> exportCsv(const std::filesystem::path&           path,
                                                Simulation&                            simulation,
                                                const FlightDataBranch&                branch,
                                                std::span<const FlightDataType* const> fields,
                                                std::span<const Unit* const>           units,
                                                const Options&                         options);

    /// The default unit of each of @p fields, in order (the unit OpenRocket's export dialog
    /// starts with: the default unit of the field's unit group). The units belong to the unit
    /// groups, which live as long as the process; a change of a default unit afterwards does not
    /// change the list.
    /// @throws BugError when @p fields holds a null pointer
    [[nodiscard]] static std::vector<const Unit*> defaultUnits(
        std::span<const FlightDataType* const> fields);

    /// Writes @p branch, the data of a parameter sweep over @p domainType, to @p stream as the
    /// class comment says: for each row, the domain value and then, for each of @p fields in
    /// order, the value of each component of the same position of @p components (by id) in the
    /// unit at the same position of @p units. The comments read the conditions, their units and
    /// the selected configuration of @p parameters, whose rocket names the components, and the
    /// configuration's name is made with @p preferences. A component the branch has no column
    /// for, or the rocket does not hold, is left out, and so is a field none of whose components
    /// is left (OpenRocket bug 132). Fails with
    /// ErrorCode::IO when the stream fails (it is in a failed state then, and holds what was
    /// written before), also when the stream throws on failure (std::ios::exceptions()): the
    /// exception does not leave the call.
    /// @throws BugError, before anything is written, when @p fields, @p components and @p units
    ///         differ in length, @p fields or @p units hold a null pointer, or @p fields holds a
    ///         type twice
    [[nodiscard]] static Result<void> exportCsv(
        std::ostream& stream, const CAParameters& parameters, const CADataBranch& branch,
        const CADomainDataType& domainType, std::span<const CADataType* const> fields,
        std::span<const std::vector<Uuid>> components, std::span<const Unit* const> units,
        const Preferences& preferences, const ComponentAnalysisOptions& options);

    /// The same into the file @p path, opened in binary mode and replaced. Fails with
    /// ErrorCode::IO when the file cannot be opened or written; a file that could be opened then
    /// holds what was written before the failure.
    /// @throws BugError as the stream overload, before the file is opened
    [[nodiscard]] static Result<void> exportCsv(
        const std::filesystem::path& path, const CAParameters& parameters,
        const CADataBranch& branch, const CADomainDataType& domainType,
        std::span<const CADataType* const> fields, std::span<const std::vector<Uuid>> components,
        std::span<const Unit* const> units, const Preferences& preferences,
        const ComponentAnalysisOptions& options);
};

}  // namespace QtRocket

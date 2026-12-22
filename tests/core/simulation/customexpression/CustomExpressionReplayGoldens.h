#pragma once

// The custom-expression replay goldens: OpenRocket's custom expressions over the stored flights of
// example designs, which tools/openrocket-expression-parser (its part "custom",
// CustomExpressionDumper.java) writes into tests/data/goldens/custom-expressions (see its
// README.md). Test-only, Qt-free: QtRocket_test_support, for the core's tests of the custom
// expressions (the GUI's tests check a run's custom expression column against the flight's
// altitude instead: tests/gui/CustomExpressionColumnChecks.h).
//
// Each file, replay-<example>.json, is the stored flight data of the first simulation of one
// example (data/examples, kCustomExpressionReplayExamples) replayed through OpenRocket's
// CustomExpressionSimulationListener: the twelve expressions of the file (the same in every file)
// are added to the loaded document in their order, every one made again afterwards (as after a
// reload: each knows the symbols of all the others), and for each stored branch a new branch is
// filled row by row: addPoint(), every stored type of the row set in the stored branch's order
// (setValue()), then postStep() of the listener on a status whose branch it is and whose
// simulation is the example's (its time step option is the one a range samples at). After each
// row the file holds the row's time and the last value of each expression's type. Stored flight
// data is read and written exactly, so these are no fresh flights: the chaotic-flight rule allows
// comparing them value for value (exactly where an expression's comparison is EXACT, within a
// tolerance where it is TOLERANCE).
//
// Every number is OpenRocket's to the last bit: Double.toString() that reads back to the same
// bits, NaN as the string "NaN" (goldenNumber()).

#include <array>
#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "QtRocket/util/Error.h"
#include "simulation/customexpression/CustomExpressionParityCases.h"

namespace QtRocket::Test
{

/// The schema version of the replay files (CustomExpressionDumper's REPLAY_SCHEMA_VERSION).
inline constexpr int kCustomExpressionReplaySchemaVersion = 1;

/// The examples whose first simulation is replayed (their files in data/examples), in the order of
/// custom-expression-inputs.txt: three of one stage and a two-stage design, whose two branches are
/// replayed each on its own.
inline constexpr std::array<std::string_view, 4> kCustomExpressionReplayExamples{
    "A simple model rocket.ork", "Clustered motors.ork", "3D printable nose cone and fins.ork",
    "Two stage high power rocket.ork"};

/// An expression of the replays.
struct CustomExpressionReplayExpression
{
    std::string                name;
    std::string                symbol;
    std::string                unit;
    std::string                expression;
    CustomExpressionComparison comparison{CustomExpressionComparison::EXACT};
};

/// One stored branch, replayed.
struct CustomExpressionReplayBranch
{
    /// The stored branch's name.
    std::string name;
    /// The names of the stored branch's types, in its order (getTypes()), each set in every row.
    std::vector<std::string> types;
    /// The symbols of the columns of rows: the time's ("t"), then the expressions'.
    std::vector<std::string> columns;
    /// Each row: the time, then the value of each expression after postStep(), in the order of
    /// columns.
    std::vector<std::vector<double>> rows;
};

/// The replay of one example.
struct CustomExpressionReplay
{
    /// The commit of OpenRocket the file was written with.
    std::string commit;
    /// The name of the example's file in data/examples.
    std::string example;
    /// The index of the replayed simulation in the document (0) and its name.
    std::size_t simulation{0};
    std::string simulationName;
    /// The simulation's time step option.
    double                                        timeStep{0.0};
    std::vector<CustomExpressionReplayExpression> expressions;
    std::vector<CustomExpressionReplayBranch>     branches;
};

/// The name of the replay file of @p example (a file of data/examples): "replay-", its name
/// without ".ork" in lower case with every run of characters other than ASCII letters and digits
/// made one '-' (none at either end), then ".json": "replay-a-simple-model-rocket.json".
[[nodiscard]] std::string customExpressionReplayFileName(std::string_view example);

/// The directory of the replay files: tests/data/goldens/custom-expressions.
[[nodiscard]] std::filesystem::path customExpressionReplayDirectory();

/// Reads the replay of @p example (a file of data/examples). Fails with ErrorCode::IO when the
/// file cannot be read and ErrorCode::PARSE when it is not a replay file of this schema: a member
/// missing or of the wrong type, a row whose length is not the columns', or columns that are not
/// "t" and the expressions' symbols.
[[nodiscard]] Result<CustomExpressionReplay> loadCustomExpressionReplay(std::string_view example);

}  // namespace QtRocket::Test

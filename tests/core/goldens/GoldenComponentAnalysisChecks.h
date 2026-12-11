#pragma once

// Comparing QtRocket's component analysis (componentanalysis/: ComponentAnalysisTables,
// CAParameterSweep; file/CsvExport's export of a sweep) with the goldens of
// GoldenComponentAnalysis.h. Test-only, Qt-free: QtRocket_test_support, so that the GUI's tests
// of the component analysis dialog can compare what they show with the same goldens.
//
// Tolerances (O-M7-10, plan section 14.6): every number within a relative 1e-9 of the golden one
// (of the larger magnitude), or within an absolute 1e-15 for a value that is zero but for
// rounding (aero_golden_tests.cpp's floor: the force coefficients of the fins of boosters at an
// angle of attack); the domain values of a sweep exactly; the structure of the tables (the rows,
// their components by golden path, names, order, hierarchy depths, the motor rows), the warnings'
// texts and the export's bytes exactly.
//
// The tables as the dialog opens are compared at the wind direction OpenRocket's Worst found:
// that of a symmetric design is rounding noise (the same CP in every direction; see
// compareWorstTheta() in GoldenDesign.h), which no port reproduces. QtRocket's own Worst is checked
// by what holds for any of several equally bad directions (checkCAWorstTheta()).

#include <ostream>
#include <string>
#include <string_view>

#include "QtRocket/componentanalysis/CADataBranch.h"
#include "QtRocket/componentanalysis/ComponentAnalysisTables.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/rocket/Rocket.h"
#include "goldens/GoldenComponentAnalysis.h"
#include "goldens/GoldenMismatches.h"

namespace QtRocket::Test
{

/// The relative tolerance of the component analysis goldens (O-M7-10).
inline constexpr double kGoldenCARelative = 1e-9;
/// The absolute tolerance of a value that is zero but for rounding.
inline constexpr double kGoldenCAZeroFloor = 1e-15;

/// How much of a component analysis golden there is to compare, or was compared.
struct GoldenCACounts
{
    int configurations{0};  ///< the configurations
    int tables{0};          ///< the sets of three tables (two per configuration, the supersonic)
    int rows{0};            ///< the rows of the stability, drag and roll tables
    int warnings{0};        ///< the warnings of the tables
    int worstThetas{0};     ///< QtRocket's Worst checked, one per configuration
    int sweeps{0};          ///< the sweeps
    int columns{0};         ///< the sweeps' columns
    int values{0};          ///< the columns' values (their minima and maxima not counted)
    int exports{0};         ///< the exports

    [[nodiscard]] bool operator==(const GoldenCACounts&) const = default;

    GoldenCACounts& operator+=(const GoldenCACounts& other);
};

/// "47 configurations, 94 tables, ...", for the messages of the tests.
[[nodiscard]] std::string toText(const GoldenCACounts& counts);

/// toText() of @p counts.
std::ostream& operator<<(std::ostream& out, const GoldenCACounts& counts);

/// What @p input holds, a configuration counted with its two tables and its worst theta, and the
/// supersonic tables.
[[nodiscard]] GoldenCACounts goldenCACounts(const GoldenCAInput& input);

/// What the comparison of a design with its golden compared and found.
struct GoldenCAComparison
{
    GoldenCACounts compared;
    std::string    report;  ///< the mismatches, empty when everything matched
};

/// Compares the tables @p actual of a configuration of @p rocket with @p expected: the wind
/// direction they were computed at (exactly), the reference length and area, every row of the
/// three tables (its component by golden path, a motor row after the row of its mount, the name,
/// the depth and the values) and the warnings' texts; the force analysis must not have failed.
/// @p prefix starts the name of every field in the report ("worst", "fixed").
void compareCATables(GoldenMismatches& m, std::string_view prefix, const GoldenCATables& expected,
                     const ComponentAnalysisTables& actual, const Rocket& rocket,
                     GoldenCACounts& counts);

/// Compares the sweep @p actual of @p rocket's selected configuration with the golden sweep
/// @p expected of @p definition: the number of points, the domain values (exactly), every golden
/// column (its component by golden path and name, its minimum, maximum and the values at
/// GoldenCASweepDefinition::storedIndices() of its path), and that QtRocket has a column of a data
/// type and a component exactly where the golden has one (of every component, or of the
/// assemblies).
void compareCASweep(GoldenMismatches& m, const GoldenCASweepDefinition& definition,
                    const GoldenCASweep& expected, const CADataBranch& actual, const Rocket& rocket,
                    GoldenCACounts& counts);

/// Checks QtRocket's own Worst on @p rocket's selected configuration, @p expected the golden
/// tables as the dialog opens (at the direction OpenRocket found): the tables at the dialog's first
/// conditions @p conditions with Worst on are computed at one of the 360 directions getWorstCP()
/// tries (isWorstCpDirection()), worstTheta() is that direction exactly when it is not the first
/// theta, the rocket's CP is the golden one (an equally bad direction: the worst CP is the same),
/// and the parameters set to the direction found compute again at it without a new theta.
void checkCAWorstTheta(GoldenMismatches& m, const GoldenCATables& expected, const Rocket& rocket,
                       const GoldenCAConditions& conditions, const Preferences& preferences);

/// Compares @p rocket with its golden @p input under @p manifest, in the order the tool computes
/// them: every flight configuration (selected while it is compared, with a BarrowmanCalculator and
/// FlightConditions of its own): its header (the id unless @p randomConfigurationId, for a
/// configuration other than the default), the tables at OpenRocket's worst direction and QtRocket's
/// Worst, and the tables at the fixed conditions; then, on the selected configuration, the tables
/// at the supersonic conditions and, at the fixed conditions (the parameters in the default units,
/// as the General tab gives them), every sweep and the export of the manifest's sweep.
/// @p preferences are those the names of the configurations are made with (the examples' store,
/// or an empty one for the test rockets). The rocket's automatic dimensions must be settled, and
/// its selection is restored.
[[nodiscard]] GoldenCAComparison compareComponentAnalysis(Rocket&                 rocket,
                                                          const GoldenCAInput&    input,
                                                          const GoldenCAManifest& manifest,
                                                          bool               randomConfigurationId,
                                                          const Preferences& preferences);

}  // namespace QtRocket::Test

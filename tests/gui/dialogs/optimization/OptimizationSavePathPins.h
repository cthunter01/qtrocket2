#pragma once

// The files OpenRocket's own Rocket optimization dialog writes with "Save path"
// (GeneralOptimizationDialog.savePath()), as the probe tools/openrocket-probes/
// optimization-save-path printed them (OptimizationSavePathProbeTranscript.h, its expected.txt
// line by line), read as pins: the probe's cases (a case of the optimizer goldens with its
// stability limits ticked or not, its evaluations put into the dialog's history as its run hands
// them over) and each case's saves in their order, a save being the CSV options its file
// chooser's panel showed (the options the previous save stored; a case starts from none stored,
// as each test does), those chosen and the text of the file written. The Save path tests of the
// Rocket optimization dialog compare QtRocket's files with them:
// GeneralOptimizationDialogTests.cpp, optimizer_save_path_tests.cpp and the exit's
// OptimizerExitGoldenResults.

#include <string>
#include <string_view>
#include <vector>

#include "QtRocket/gui/util/CsvOptionValues.h"

namespace QtRocket::Gui::Test
{

/// A save of the probe (its SAVE block): its name (the file's, without the ".csv" Save path adds),
/// the CSV options its panel showed and those chosen (a CsvOptionValues as Save path's question
/// asks and is answered: the separator itself, " " or "\t" for the panel's SPACE and TAB, and the
/// one comment option, "Include header line"), and the text of the file, each line ended by '\n'.
struct SavePathPin
{
    std::string     name;
    CsvOptionValues shown;
    CsvOptionValues chosen;
    std::string     text;
};

/// A case of the probe (its CASE block): its name, the optimizer goldens' case whose evaluations
/// the history holds, the example, whether the minimum and maximum stability limits are ticked,
/// the counts of FRAGILE (the numbers whose text changes within a relative 1e-9: the modifiers'
/// values, computed bit for bit alike, may be; the stabilities and the parameter's values, of the
/// aerodynamics, must not be) and the saves in their order.
struct SavePathCasePin
{
    std::string              name;
    std::string              golden;
    std::string              example;
    bool                     minimum{false};
    bool                     maximum{false};
    int                      fragileModifiers{-1};
    int                      fragileStabilities{-1};
    int                      fragileValues{-1};
    std::vector<SavePathPin> saves;
};

/// The probe's cases in its order, read from its transcript (a test failure for each line not of
/// the transcript's form, and for a file whose text is not the END line's count of lines and
/// bytes).
[[nodiscard]] std::vector<SavePathCasePin> optimizationSavePathCases();

/// The probe's case @p name ("fin-height"); an empty case (no name, no saves), and a test failure,
/// when there is none.
[[nodiscard]] SavePathCasePin optimizationSavePathCase(std::string_view name);

/// The probe's save @p name ("fin-height-header"); an empty save (no name, the default options, no
/// text), and a test failure, when there is none.
[[nodiscard]] SavePathPin optimizationSavePath(std::string_view name);

}  // namespace QtRocket::Gui::Test

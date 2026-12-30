#pragma once

// The golden family print-templates (tools/openrocket-print, its README.md): what OpenRocket's
// Print design info prints of a design's templates, with QtRocket's fixes of OpenRocket's bugs
// 192-198 and 209 applied by the generator, in tests/data/goldens/print/print-templates/. Its
// manifest.json lists the designs (the 16 examples and the family's synthetic designs, whose .ork
// files it holds in designs/) and the fixes; each design's <name>.json holds its parts (every
// nose cone, transition, centering ring and fin template in the strategies' orders, then the fin
// marking guide: size, fields, the drawing at offset (0, 0) and the drawing printed at the
// manifest's offset, each a list of drawing calls in PrintItemTranscript.h's golden notation) and
// its page layouts (the template items printed on a paper: TemplatePrintPlan's parts, sections,
// pages and placements); rule.json holds the rule. Where a fix changes a record, the record holds
// OpenRocket's beside QtRocket's ("java"), and the file's "toolFixes" lists it under the fix.

#include <filesystem>
#include <ostream>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>
#include <nlohmann/json_fwd.hpp>

#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/print/TemplatePrintPlan.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{
class Rocket;
}

namespace QtRocket::Test
{

/// How far a coordinate of a drawing may be from the family's (decision O-M8-4: the doubles are
/// written in full, and every platform's last bits of sin, cos and atan2 stay well within).
inline constexpr double kPrintTemplatesTolerance = 1e-9;

/// A design of the family.
struct PrintTemplatesDesign
{
    /// Its name: the golden input's for an example ("example-a-simple-model-rocket"), the
    /// synthetic design's ("edge-rings").
    std::string name;
    /// "example" or "synthetic".
    std::string kind;
    /// The design file, relative to the repository ("data/examples/A simple model rocket.ork",
    /// "tests/data/goldens/print/print-templates/designs/edge-rings.ork").
    std::string source;
    /// Its file of the family ("edge-rings.json").
    std::string file;
};

/// What GoogleTest prints for the design of a test that failed: its name.
// NOLINTNEXTLINE(readability-identifier-naming): the name GoogleTest looks for
inline void PrintTo(const PrintTemplatesDesign& design, std::ostream* out)
{
    *out << design.name;
}

/// tests/data/goldens/print/print-templates in the source tree.
[[nodiscard]] std::filesystem::path printTemplatesGoldenDir();

/// The family's file @p file ("manifest.json", "rule.json", "edge-rings.json"), parsed.
[[nodiscard]] Result<nlohmann::json> loadPrintTemplatesFile(std::string_view file);

/// The designs of the family's manifest, in its order (read once per test process); empty when
/// the manifest cannot be read, which PrintTemplatesGoldenTables reports.
[[nodiscard]] const std::vector<PrintTemplatesDesign>& printTemplatesDesigns();

/// The name of the test of a design, for INSTANTIATE_TEST_SUITE_P: its name with '_' for '-'.
[[nodiscard]] std::string printTemplatesDesignTestName(
    const ::testing::TestParamInfo<PrintTemplatesDesign>& info);

/// The design file of @p design in the source tree.
[[nodiscard]] std::filesystem::path printTemplatesDesignPath(const PrintTemplatesDesign& design);

/// Loads @p design as the generator loaded it: without component presets, then settled
/// (loadSettledPrintDesign() of PrintTemplateDesigns.h).
[[nodiscard]] Result<LoadedDocument> loadPrintTemplatesDesign(const PrintTemplatesDesign& design);

/// The plan of @p layout, an entry of a design file's "layouts": what the family's layouts print of
/// @p rocket (the print dialog's tree with every template ticked and "Show by stage" on: the nose
/// cone, transition and centering ring templates, the fin templates of every stage of
/// getStageList(), the fin marking guide) on the layout's paper in its orientation. An Error for
/// a layout that names no paper.
[[nodiscard]] Result<TemplatePrintPlan> printTemplatesPlan(const Rocket&         rocket,
                                                           const nlohmann::json& layout);

/// The drawing calls of a JSON array of strings (a record's "items").
[[nodiscard]] std::vector<std::string> printTemplatesLines(const nlohmann::json& items);

}  // namespace QtRocket::Test

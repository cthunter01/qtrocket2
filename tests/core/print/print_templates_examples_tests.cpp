#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/print/CenteringRingStrategy.h"
#include "QtRocket/print/PrintSettings.h"
#include "QtRocket/print/PrintableCenteringRing.h"
#include "QtRocket/print/PrintableFinSet.h"
#include "QtRocket/print/PrintableNoseCone.h"
#include "QtRocket/rocket/CenteringRing.h"
#include "QtRocket/rocket/FinSet.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/util/Error.h"
#include "file/DesignFileEnvironment.h"
#include "goldens/GoldenExamples.h"
#include "print/PrintTemplateDesigns.h"

// The templates of OpenRocket's sixteen examples: the size of every nose cone, centering ring and
// fin template, the nose cones' x offset, the fin templates' minimum x and y, and each ring's
// motor mounts and holes, against OpenRocket's (commit 5f164fd0e: the print-templates scout's
// probe PrintTemplatesProbe of the Milestone 8 scouting, which loaded the designs without
// component presets, as the tests do, and did not settle them; the tests settle them, which
// changes none of these values: the probe part-templates of tools/openrocket-print/probes prints
// both states of six of them, "Dual parachute deployment" among them, and the golden family
// print-templates, settled, holds the same records). Sizes and offsets exactly, but where QtRocket
// fixes an OpenRocket bug (kNoseConeDifferences); the holes, which the transcript prints with 4
// decimals, within kHoleTolerance and in any order (Java's HashSet of holes has none). The full
// drawing of every template is the print-templates golden family's.

namespace
{

using QtRocket::CenteringRing;
using QtRocket::FinSet;
using QtRocket::InnerTube;
using QtRocket::LoadedDocument;
using QtRocket::NoseCone;
using QtRocket::PrintableCenteringRing;
using QtRocket::PrintableFinSet;
using QtRocket::PrintableNoseCone;
using QtRocket::PrintSettings;
using QtRocket::Result;
using QtRocket::Rocket;
using QtRocket::Test::DesignFileEnvironment;
using QtRocket::Test::ExampleSource;
using QtRocket::Test::finSetsToPrint;
using QtRocket::Test::GoldenExample;
using QtRocket::Test::goldenExamples;
using QtRocket::Test::loadSettledGoldenExample;
using QtRocket::Test::noseConesToPrint;

namespace CenteringRingStrategy = QtRocket::CenteringRingStrategy;

/// A nose cone template: its example, its component's name and its size (every example's x
/// offset is 0).
struct NoseConeRow
{
    std::string_view example;
    std::string_view name;
    int              width;
    int              height;
};

/// A fin template: its example, its component's name, its size and its minimum x and y.
struct FinSetRow
{
    std::string_view example;
    std::string_view name;
    int              width;
    int              height;
    int              minX;
    int              minY;
};

/// A hole of a ring template (centre and radius in points); a radius of 0 is no hole.
struct ExpectedHole
{
    double centerX;
    double centerY;
    double radius;
};

/// The most holes a ring of the examples has.
constexpr std::size_t kMaxHoles = 4;

/// A centering ring template: its example, its component's name, its motor mounts' names as Java
/// joins them, its size (square) and its holes.
struct RingRow
{
    std::string_view                    example;
    std::string_view                    name;
    std::string_view                    mounts;
    int                                 size;
    std::array<ExpectedHole, kMaxHoles> holes;
};

// NOLINTBEGIN(modernize-use-designated-initializers): the transcript's values, row by row
constexpr std::array kExampleNoseCones = std::to_array<NoseConeRow>({
    {"3D printable nose cone and fins.ork", "Printable nose cone", 74, 344},
    {"A simple model rocket.ork", "Nose cone", 74, 344},
    {"ARC payload rocket.ork", "Nose cone", 163, 565},
    {"Airstart timing.ork", "Nose cone", 556, 1947},
    {"Chute release.ork", "Nose cone", 183, 880},
    {"Clustered motors.ork", "Nose cone", 159, 386},
    {"Deployable payload.ork", "Nose cone", 74, 344},
    {"Dual parachute deployment.ork", "Nose cone", 164, 806},
    {"Parallel booster staging.ork", "Nose Cone", 166, 903},
    {"Parallel booster staging.ork", "Nose Cone", 99, 183},
    {"Pods--airframes and winglets.ork", "Nose Cone", 99, 417},
    {"Pods--airframes and winglets.ork", "Pod nose", 42, 93},
    {"Pods--airframes and winglets.ork", "Pod tail", 42, 39},
    {"Pods--powered with recovery deployment.ork", "Nose Cone", 74, 354},
    {"Pods--powered with recovery deployment.ork", "Nose Cone", 56, 230},
    {"Simulation extensions.ork", "Nose cone", 400, 1818},
    {"Simulation scripting.ork", "Nose cone", 400, 1818},
    {"Three stage low power rocket.ork", "Nose cone", 74, 344},
    {"Tube fin rocket.ork", "Nose cone", 74, 379},
    {"Two stage high power rocket.ork", "Nose Cone", 291, 1065},
});
constexpr std::array kExampleFinSets   = std::to_array<FinSetRow>({
    {"3D printable nose cone and fins.ork", "Trapezoidal fin set", 217, 86, 0, 0},
    {"A simple model rocket.ork", "Trapezoidal fin set", 217, 86, 0, 0},
    {"ARC payload rocket.ork", "Trapezoidal fin set #1", 214, 158, 0, 0},
    {"ARC payload rocket.ork", "Trapezoidal fin set #2", 214, 158, 0, 0},
    {"ARC payload rocket.ork", "Trapezoidal fin set #3", 214, 158, 0, 0},
    {"Airstart timing.ork", "Trapezoidal fin set", 968, 539, 0, -193},
    {"Chute release.ork", "Trapezoidal fin set", 571, 275, 0, -50},
    {"Clustered motors.ork", "Elliptical fin set", 171, 171, 0, 0},
    {"Deployable payload.ork", "Trapezoidal fin set", 145, 86, 0, 0},
    {"Dual parachute deployment.ork", "Trapezoidal fin set", 433, 239, 0, -22},
    {"Parallel booster staging.ork", "Trapezoidal Fin Set", 217, 145, 0, 0},
    {"Parallel booster staging.ork", "Trapezoidal Fin Set", 217, 145, 0, 0},
    {"Parallel booster staging.ork", "Trapezoidal Fin Set", 217, 145, 0, 0},
    {"Pods--airframes and winglets.ork", "Cockpit", 142, 20, 0, 0},
    {"Pods--airframes and winglets.ork", "Wings", 505, 144, 0, 0},
    {"Pods--airframes and winglets.ork", "Vertical stabilizer", 145, 91, 0, 0},
    {"Pods--airframes and winglets.ork", "Horizontal stabilizer", 80, 55, 0, 0},
    {"Pods--airframes and winglets.ork", "Left ventral fin", 217, 46, 0, 0},
    {"Pods--airframes and winglets.ork", "Right ventral fin", 217, 46, 0, 0},
    {"Pods--powered with recovery deployment.ork", "Trapezoidal Fin Set", 185, 171, 0, 0},
    {"Pods--powered with recovery deployment.ork", "Trapezoidal Fin Set", 185, 171, 0, 0},
    {"Simulation extensions.ork", "CONTROL", 142, 284, 0, 0},
    {"Simulation extensions.ork", "Main fin set #1", 1404, 525, 0, 0},
    {"Simulation extensions.ork", "Main fin set #2", 1404, 525, 0, 0},
    {"Simulation extensions.ork", "Main fin set #3", 1404, 525, 0, 0},
    {"Simulation scripting.ork", "CONTROL", 142, 284, 0, 0},
    {"Simulation scripting.ork", "Main fin set #1", 1404, 525, 0, 0},
    {"Simulation scripting.ork", "Main fin set #2", 1404, 525, 0, 0},
    {"Simulation scripting.ork", "Main fin set #3", 1404, 525, 0, 0},
    {"Three stage low power rocket.ork", "Trapezoidal fin set", 213, 86, 0, 0},
    {"Three stage low power rocket.ork", "Freeform fin set", 298, 114, 0, 0},
    {"Three stage low power rocket.ork", "Trapezoidal fin set", 227, 114, 0, 0},
    {"Two stage high power rocket.ork", "Trapezoidal Fin Set", 415, 465, 0, -32},
    {"Two stage high power rocket.ork", "Trapezoidal Fin Set", 415, 554, 0, -85},
});
constexpr std::array kExampleRings     = std::to_array<RingRow>({
    {"3D printable nose cone and fins.ork",
     "Centering ring",
     "Inner Tube",
     65,
     {{{32.8683, 32.8683, 30.7559}}}},
    {"3D printable nose cone and fins.ork",
     "Centering ring",
     "Inner Tube",
     65,
     {{{32.8683, 32.8683, 30.7559}}}},
    {"A simple model rocket.ork",
     "Centering ring",
     "Inner Tube",
     65,
     {{{32.5984, 32.5984, 26.9291}}}},
    {"A simple model rocket.ork",
     "Centering ring",
     "Inner Tube",
     65,
     {{{32.5984, 32.5984, 26.9291}}}},
    {"ARC payload rocket.ork", "Centering ring", "Inner Tube", 156, {{{78.3, 78.3, 45.54}}}},
    {"ARC payload rocket.ork", "Centering ring", "Inner Tube", 156, {{{78.3, 78.3, 45.54}}}},
    {"Airstart timing.ork",
     "Centering ring",
     "54mm center, 38mm airstart",
     540,
     {{{270.432, 270.432, 81.936},
       {349.5615, 422.4383, 59.364},
       {362.5085, 125.9008, 59.364},
       {99.226, 262.957, 59.364}}}},
    {"Airstart timing.ork",
     "Centering ring",
     "54mm center, 38mm airstart",
     540,
     {{{270.432, 270.432, 81.936},
       {349.5615, 422.4383, 59.364},
       {362.5085, 125.9008, 59.364},
       {99.226, 262.957, 59.364}}}},
    {"Chute release.ork", "Centering ring", "Inner Tube", 175, {{{87.552, 87.552, 43.488}}}},
    {"Chute release.ork", "Centering ring", "Inner Tube", 175, {{{87.552, 87.552, 43.488}}}},
    {"Clustered motors.ork",
     "Centering ring",
     "Clustered Inner Tube",
     150,
     {{{104.7402, 104.7402, 26.9291},
       {104.7402, 45.4961, 26.9291},
       {45.4961, 104.7402, 26.9291},
       {45.4961, 45.4961, 26.9291}}}},
    {"Clustered motors.ork",
     "Centering ring",
     "Clustered Inner Tube",
     150,
     {{{104.7402, 104.7402, 26.9291},
       {104.7402, 45.4961, 26.9291},
       {45.4961, 104.7402, 26.9291},
       {45.4961, 45.4961, 26.9291}}}},
    {"Clustered motors.ork",
     "Centering ring",
     "Pressure distribution tube",
     150,
     {{{75.1181, 75.1181, 28.3465}}}},
    {"Clustered motors.ork",
     "Centering ring",
     "Pressure distribution tube",
     150,
     {{{75.1181, 75.1181, 28.3465}}}},
    {"Deployable payload.ork", "Centering ring", "Inner Tube", 65, {{{32.5984, 32.5984, 26.9291}}}},
    {"Deployable payload.ork", "Centering ring", "Inner Tube", 65, {{{32.5984, 32.5984, 26.9291}}}},
    {"Dual parachute deployment.ork",
     "Centering Ring",
     "Inner Tube",
     154,
     {{{77.472, 77.472, 57.6}}}},
    {"Dual parachute deployment.ork",
     "Centering Ring",
     "Inner Tube",
     154,
     {{{77.472, 77.472, 57.6}}}},
    {"Dual parachute deployment.ork",
     "Centering Ring",
     "Inner Tube",
     154,
     {{{77.472, 77.472, 57.6}}}},
    {"Parallel booster staging.ork",
     "Centering Ring",
     "Booster Motor Tube",
     92,
     {{{46.116, 46.116, 35.208}}}},
    {"Parallel booster staging.ork",
     "Centering Ring",
     "Booster Motor Tube",
     92,
     {{{46.116, 46.116, 35.208}}}},
    {"Pods--airframes and winglets.ork",
     "Forward centering ring",
     "",
     92,
     {{{46.116, 46.116, 26.568}}}},
    {"Pods--airframes and winglets.ork",
     "Aft centering ring",
     "",
     92,
     {{{46.116, 46.116, 26.568}}}},
    {"Pods--powered with recovery deployment.ork",
     "Centering Ring",
     "Inner Tube",
     41,
     {{{20.8267, 20.8267, 19.476}}}},
    {"Pods--powered with recovery deployment.ork",
     "Centering Ring",
     "Inner Tube",
     41,
     {{{20.8267, 20.8267, 19.476}}}},
    {"Simulation extensions.ork",
     "Centering ring",
     "Inner Tube",
     368,
     {{{184.252, 184.252, 113.3858}}}},
    {"Simulation extensions.ork",
     "Centering ring",
     "Inner Tube",
     368,
     {{{184.252, 184.252, 113.3858}}}},
    {"Simulation extensions.ork",
     "Centering ring",
     "Inner Tube",
     368,
     {{{184.252, 184.252, 113.3858}}}},
    {"Simulation scripting.ork",
     "Centering ring",
     "Inner Tube",
     368,
     {{{184.252, 184.252, 113.3858}}}},
    {"Simulation scripting.ork",
     "Centering ring",
     "Inner Tube",
     368,
     {{{184.252, 184.252, 113.3858}}}},
    {"Simulation scripting.ork",
     "Centering ring",
     "Inner Tube",
     368,
     {{{184.252, 184.252, 113.3858}}}},
    {"Three stage low power rocket.ork",
     "Centering ring",
     "Inner Tube",
     65,
     {{{32.5984, 32.5984, 26.9291}}}},
    {"Three stage low power rocket.ork",
     "Centering ring",
     "Inner Tube",
     65,
     {{{32.5984, 32.5984, 26.9291}}}},
    {"Three stage low power rocket.ork",
     "Centering ring",
     "Inner Tube",
     65,
     {{{32.5984, 32.5984, 26.9291}}}},
    {"Three stage low power rocket.ork",
     "Centering ring",
     "Inner Tube",
     65,
     {{{32.5984, 32.5984, 26.9291}}}},
    {"Three stage low power rocket.ork",
     "Centering ring",
     "Inner Tube",
     65,
     {{{32.5984, 32.5984, 26.9291}}}},
    {"Three stage low power rocket.ork",
     "Centering ring",
     "Inner Tube",
     65,
     {{{32.5984, 32.5984, 26.9291}}}},
    {"Two stage high power rocket.ork",
     "Centering Ring",
     "Inner Tube",
     280,
     {{{140.292, 140.292, 111.708}}}},
    {"Two stage high power rocket.ork",
     "Centering Ring",
     "Sustainer Motor Mount",
     215,
     {{{107.892, 107.892, 58.968}}}},
    {"Two stage high power rocket.ork",
     "Centering Ring",
     "Sustainer Motor Mount",
     215,
     {{{107.892, 107.892, 58.968}}}},
    {"Two stage high power rocket.ork",
     "Centering Ring",
     "Inner Tube",
     280,
     {{{140.292, 140.292, 111.708}}}},
    {"Two stage high power rocket.ork",
     "Centering Ring",
     "Inner Tube",
     280,
     {{{140.292, 140.292, 111.708}}}},
    {"Two stage high power rocket.ork",
     "Centering Ring",
     "Inner Tube",
     280,
     {{{140.292, 140.292, 111.708}}}},
    {"Two stage high power rocket.ork",
     "Centering Ring",
     "Booster motor mount",
     280,
     {{{140.292, 140.292, 58.968}}}},
    {"Two stage high power rocket.ork",
     "Centering Ring",
     "Booster motor mount",
     280,
     {{{140.292, 140.292, 58.968}}}},
});
// NOLINTEND(modernize-use-designated-initializers)

/// The absolute tolerance of a hole's numbers: the transcript's 4 decimals.
constexpr double kHoleTolerance = 5e-5 + 1e-9;

/// "<name> <width>x<height> xOffset=<x>" of every nose cone template of @p rocket.
[[nodiscard]] std::vector<std::string> noseConeLines(const Rocket& rocket)
{
    std::vector<std::string> lines;
    for (const NoseCone* const cone : noseConesToPrint(rocket))
    {
        const PrintableNoseCone part(*cone);
        lines.push_back(std::format("{} {}x{} xOffset={}", cone->getName(), part.getWidth(),
                                    part.getHeight(), part.getXOffset()));
    }
    return lines;
}

/// A nose cone template whose size QtRocket's fix of an OpenRocket bug changes: the size it has
/// here, and why.
struct NoseConeDifference
{
    std::string_view example;
    std::string_view name;
    int              width;
    int              height;
    std::string_view why;
};

/// The examples' nose cone templates QtRocket makes otherwise than OpenRocket.
constexpr auto kNoseConeDifferences = std::to_array<NoseConeDifference>({
    {.example = "Pods--airframes and winglets.ork",
     .name    = "Pod tail",
     .width   = 42,
     .height  = 69,
     .why     = "OpenRocket bug 196: a flipped cone's fore shoulder, 0.010414 m (29.52 points) "
                "long, counts in the height (39 in OpenRocket, which draws the shoulder above "
                "the slot)"},
});

/// The difference of the nose cone @p name of @p example, or null.
[[nodiscard]] const NoseConeDifference* noseConeDifference(std::string_view example,
                                                           std::string_view name)
{
    for (const NoseConeDifference& difference : kNoseConeDifferences)
    {
        if (difference.example == example && difference.name == name)
        {
            return &difference;
        }
    }
    return nullptr;
}

/// The lines of noseConeLines() the table gives for @p example, with QtRocket's differences.
[[nodiscard]] std::vector<std::string> expectedNoseConeLines(std::string_view example)
{
    std::vector<std::string> lines;
    for (const NoseConeRow& row : kExampleNoseCones)
    {
        if (row.example != example)
        {
            continue;
        }
        const NoseConeDifference* const difference = noseConeDifference(row.example, row.name);
        lines.push_back(std::format("{} {}x{} xOffset=0", row.name,
                                    difference != nullptr ? difference->width : row.width,
                                    difference != nullptr ? difference->height : row.height));
    }
    return lines;
}

/// "<name> <width>x<height> minX=<x> minY=<y>" of every fin template of @p rocket.
[[nodiscard]] std::vector<std::string> finSetLines(const Rocket& rocket)
{
    std::vector<std::string> lines;
    for (const FinSet* const finSet : finSetsToPrint(rocket))
    {
        const PrintableFinSet part(*finSet, PrintSettings::kDefaultTemplateFillColor,
                                   PrintSettings::kDefaultTemplateBorderColor);
        lines.push_back(std::format("{} {}x{} minX={} minY={}", finSet->getName(), part.getWidth(),
                                    part.getHeight(), part.getMinX(), part.getMinY()));
    }
    return lines;
}

/// The lines of finSetLines() the table gives for @p example.
[[nodiscard]] std::vector<std::string> expectedFinSetLines(std::string_view example)
{
    std::vector<std::string> lines;
    for (const FinSetRow& row : kExampleFinSets)
    {
        if (row.example == example)
        {
            lines.push_back(std::format("{} {}x{} minX={} minY={}", row.name, row.width, row.height,
                                        row.minX, row.minY));
        }
    }
    return lines;
}

/// The names of @p mounts as Java's List.toString() joins them (without the brackets).
[[nodiscard]] std::string mountNames(const std::vector<const InnerTube*>& mounts)
{
    std::string names;
    for (const InnerTube* const mount : mounts)
    {
        names += (names.empty() ? "" : ", ") + mount->getName();
    }
    return names;
}

/// "<name> mounts=[<names>] <size>x<size> holes=<count>" of every ring template of @p rocket.
[[nodiscard]] std::vector<std::string> ringLines(const Rocket& rocket)
{
    std::vector<std::string> lines;
    for (const CenteringRing* const ring : CenteringRingStrategy::goDeep(rocket))
    {
        const auto part = CenteringRingStrategy::render(*ring);
        lines.push_back(std::format("{} mounts=[{}] {}x{} holes={}", ring->getName(),
                                    mountNames(CenteringRingStrategy::findMotorMount(*ring)),
                                    part->getWidth(), part->getHeight(),
                                    part->getInnerCenterPoints().size()));
    }
    return lines;
}

/// The holes of @p row (those of a positive radius).
[[nodiscard]] std::vector<ExpectedHole> expectedHolesOf(const RingRow& row)
{
    std::vector<ExpectedHole> holes;
    for (const ExpectedHole& hole : row.holes)
    {
        if (hole.radius > 0)
        {
            holes.push_back(hole);
        }
    }
    return holes;
}

/// The lines of ringLines() the table gives for @p example.
[[nodiscard]] std::vector<std::string> expectedRingLines(std::string_view example)
{
    std::vector<std::string> lines;
    for (const RingRow& row : kExampleRings)
    {
        if (row.example == example)
        {
            lines.push_back(std::format("{} mounts=[{}] {}x{} holes={}", row.name, row.mounts,
                                        row.size, row.size, expectedHolesOf(row).size()));
        }
    }
    return lines;
}

/// @p holes sorted by centre x, then centre y, then radius.
[[nodiscard]] std::vector<ExpectedHole> sortedHoles(std::vector<ExpectedHole> holes)
{
    std::ranges::sort(holes, [](const ExpectedHole& a, const ExpectedHole& b) {
        if (a.centerX != b.centerX)
        {
            return a.centerX < b.centerX;
        }
        return a.centerY != b.centerY ? a.centerY < b.centerY : a.radius < b.radius;
    });
    return holes;
}

/// Whether @p actual are @p expected, in any order, within kHoleTolerance.
[[nodiscard]] bool sameHoles(const std::vector<ExpectedHole>& actual,
                             const std::vector<ExpectedHole>& expected)
{
    const std::vector<ExpectedHole> a = sortedHoles(actual);
    const std::vector<ExpectedHole> e = sortedHoles(expected);
    return a.size() == e.size() &&
           std::ranges::equal(a, e, [](const ExpectedHole& x, const ExpectedHole& y) {
               return std::abs(x.centerX - y.centerX) <= kHoleTolerance &&
                      std::abs(x.centerY - y.centerY) <= kHoleTolerance &&
                      std::abs(x.radius - y.radius) <= kHoleTolerance;
           });
}

/// The names of the ring templates of @p rocket whose holes are not those of the table's rows
/// for @p example (in order; empty when they all are, or when the counts differ, which
/// ringLines() shows).
[[nodiscard]] std::vector<std::string> ringsWithOtherHoles(const Rocket&    rocket,
                                                           std::string_view example)
{
    std::vector<const RingRow*> rows;
    for (const RingRow& row : kExampleRings)
    {
        if (row.example == example)
        {
            rows.push_back(&row);
        }
    }
    const std::vector<const CenteringRing*> rings = CenteringRingStrategy::goDeep(rocket);
    std::vector<std::string>                names;
    for (std::size_t i = 0; i < rings.size() && i < rows.size(); ++i)
    {
        std::vector<ExpectedHole> actual;
        for (const PrintableCenteringRing::Hole& hole :
             CenteringRingStrategy::render(*rings[i])->getInnerCenterPoints())
        {
            actual.push_back({.centerX = static_cast<double>(hole.centerX),
                              .centerY = static_cast<double>(hole.centerY),
                              .radius  = static_cast<double>(hole.radius)});
        }
        if (!sameHoles(actual, expectedHolesOf(*rows[i])))
        {
            names.push_back(std::format("{} #{}", rings[i]->getName(), i));
        }
    }
    return names;
}

/// Loads @p example and compares its templates with the tables.
void expectTemplatesOfExample(const GoldenExample& example)
{
    const Result<LoadedDocument> loaded = loadSettledGoldenExample(
        example, ExampleSource::ORIGINAL, DesignFileEnvironment::Presets::NONE);
    if (!loaded)
    {
        ADD_FAILURE() << example.file << ": " << loaded.error().message;
        return;
    }
    const Rocket& rocket = loaded->document->getRocket();
    EXPECT_EQ(noseConeLines(rocket), expectedNoseConeLines(example.file));
    EXPECT_EQ(finSetLines(rocket), expectedFinSetLines(example.file));
    EXPECT_EQ(ringLines(rocket), expectedRingLines(example.file));
    EXPECT_EQ(ringsWithOtherHoles(rocket, example.file), std::vector<std::string>{});
}

class PrintTemplatesOfExamples : public ::testing::TestWithParam<GoldenExample>
{ };

TEST_P(PrintTemplatesOfExamples, AreOpenRockets)
{
    expectTemplatesOfExample(GetParam());
}

INSTANTIATE_TEST_SUITE_P(Examples, PrintTemplatesOfExamples, ::testing::ValuesIn(goldenExamples()),
                         QtRocket::Test::goldenExampleTestName);

TEST(PrintTemplatesOfExamples, TheTablesHoldEveryExample)
{
    // Every row names an example of the manifest (a renamed example would leave its rows
    // unchecked). The names as strings: GCC's -O3 -Wnull-dereference refuses an EXPECT_EQ of
    // string_views.
    std::vector<std::string> unknown;
    const auto               check = [&](std::string_view example) {
        if (QtRocket::Test::findGoldenExample(example) == nullptr)
        {
            unknown.emplace_back(example);
        }
    };
    for (const NoseConeRow& row : kExampleNoseCones)
    {
        check(row.example);
    }
    for (const FinSetRow& row : kExampleFinSets)
    {
        check(row.example);
    }
    for (const RingRow& row : kExampleRings)
    {
        check(row.example);
    }
    EXPECT_EQ(unknown, std::vector<std::string>{});
}

}  // namespace

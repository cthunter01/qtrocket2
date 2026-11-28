// QtRocket's ComponentScaler against OpenRocket's scale dialog (the exit check E4 of Milestone 5):
// the cases of the gui-pins family scale-dialog (tests/data/goldens/gui/scale-dialog/
// scale-dialog.json, GoldenScaleDialog.h; tools/openrocket-gui-pins/scale-dialog/cases.txt), each
// OpenRocket's real ScaleDialog on a design of the repository, the steps a user takes in it and
// Scale or Cancel.
//
// Each case's design is loaded as the probe loaded it (in the environment of its kind, the
// bundled motors or TestRockets' seven, the six presets of the example designs) and settled (the
// probe settled it as the golden harness settles a design: OpenRocket's window paints the design
// before a user can open the dialog), then saved: the save before, which is compared with
// OpenRocket's save before (save with save: the getters of automatic dimensions store what they
// compute, so a save depends on the reads before it). The dialog's own reads follow (its initial
// size: every symmetric component's diameter for no or several selected components, the selected
// component's otherwise), then the scale of the case's final state (scope, multiplier, the two
// check boxes) as the dialog's Scale does it: the rocket's events off, ComponentScaler::
// scaleDesign() (doScale() without its undo item, which is the GUI's DesignScaling), the events on
// again and AEROMASS_CHANGE fired; nothing for Cancel. Then the save after: the lines it changes
// are compared with OpenRocket's line for line, their numbers included (compareScaledSave()), and
// the fin sets' tabs before and after with OpenRocket's (compareScaledFinTabs()).
//
// Exactly: every scaled value is a stored value times the multiplier (a mass times its cube), a
// tab's position goes between its offset methods with + and -, and an automatic dimension is a
// neighbour's, so the saves are the same text on every platform. QtRocket's three fixes of
// OpenRocket bugs are the only differences, each listed with its reason in kScaleSaveDifferences
// (GoldenScaleDialog.h; the GUI's tests of the dialog apply the same list):
// - bug 67, the tab of a trapezoidal fin moved off the fin: QtRocket's tab is scaled in place (its
//   offset and edges are those before times the multiplier, within kScaledTabTolerance: the saved
//   offset is worked out from the tab's position); in the saves wherever a fin has a tab, in the
//   tabs' records of every scaled fin set whose tab OpenRocket moved (counted by group: CaseGroup);
// - bug 70, override masses and CG overrides scaled only with "Scale component offsets": QtRocket's
//   save has them scaled where OpenRocket's left them;
// - bug 72, tube fin sets never scaled: QtRocket's save has their length and wall scaled.

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>
// The complete nlohmann::json, whose members the tests call; the include-cleaner check counts only
// the name, which json_fwd.hpp declares.
// NOLINTNEXTLINE(misc-include-cleaner)
#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/rocket/ComponentChangeEvent.h"
#include "QtRocket/rocket/ComponentScaler.h"
#include "QtRocket/rocket/FinSet.h"
#include "QtRocket/rocket/ParallelStage.h"
#include "QtRocket/rocket/PodSet.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/SymmetricComponent.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/MathUtil.h"
#include "goldens/GoldenData.h"
#include "goldens/GoldenGuiReference.h"
#include "goldens/GoldenScaleDialog.h"

namespace
{

using QtRocket::ComponentScaler;
using QtRocket::OpenRocketDocument;
using QtRocket::Result;
using QtRocket::Rocket;
using QtRocket::RocketComponent;
using QtRocket::Test::ScaleComparison;
using QtRocket::Test::ScaleDialogCase;

/// The cases of the file (cases.txt).
constexpr std::size_t kCases = 98;

/// A group of the cases, by the prefixes of their ids, scaled by a test of its own (so that ctest
/// runs them side by side), with what its cases hold.
struct CaseGroup
{
    std::array<std::string_view, 5> prefixes;
    std::size_t                     cases{0};
    /// OpenRocket's changed lines of the cases' saves, every one of them compared.
    std::size_t changedLines{0};
    /// The scaled fin sets whose tab OpenRocket's scale moved off its place (bug 67), in the
    /// saves where the fin has a tab and in the tabs' records of every fin set.
    std::size_t movedTabs{0};
};

/// The whole rocket of every example at several factors.
constexpr CaseGroup kExamples{
    .prefixes = {"ex-"}, .cases = 25, .changedLines = 3268, .movedTabs = 39};
/// The test rockets' re-saves, the coverage document, the GUI reference's design and the
/// shoulders of three legacy files' transitions.
constexpr CaseGroup kOtherDesigns{.prefixes     = {"tr-", "cov-", "gui-", "shoulder-"},
                                  .cases        = 24,
                                  .changedLines = 1320,
                                  .movedTabs    = 16};
/// The scopes, selections and steps of the dialog ("A simple model rocket" mostly).
constexpr CaseGroup kSelections{
    .prefixes = {"sel-", "cpl-"}, .cases = 31, .changedLines = 540, .movedTabs = 7};
/// Scale Fin, pod sets, booster sets and rail buttons, masses, tube fins.
constexpr CaseGroup kParts{.prefixes     = {"fin-", "pods-", "boosters-", "mass-", "tube-"},
                           .cases        = 18,
                           .changedLines = 334,
                           .movedTabs    = 4};

constexpr std::array<const CaseGroup*, 4> kGroups{&kExamples, &kOtherDesigns, &kSelections,
                                                  &kParts};

/// Whether the case @p id belongs to @p group.
[[nodiscard]] bool inGroup(std::string_view id, const CaseGroup& group)
{
    return std::ranges::any_of(group.prefixes, [id](std::string_view prefix) {
        return !prefix.empty() && id.starts_with(prefix);
    });
}

/// The dialog's initial "Scale from" (ScaleDialog.init(); below 1 mm its DEFAULT_INITIAL_SIZE,
/// 0.1 m rounded in the default length unit), from QtRocket's getters of the settled design: for
/// no or several selected components OpenRocket's rule, the last symmetric component's diameter,
/// or with @p fixed QtRocket's fix of bug 71, the largest; for one selected component a symmetric
/// component's diameter, a booster set's or pod set's radius offset, any other's length.
[[nodiscard]] double initialSize(const Rocket&                        rocket,
                                 const std::vector<RocketComponent*>& selection, bool fixed)
{
    double size = 0;
    if (selection.size() == 1)
    {
        const RocketComponent* component = selection.front();
        if (const auto* symmetric = dynamic_cast<const QtRocket::SymmetricComponent*>(component))
        {
            size = QtRocket::MathUtil::max(symmetric->getForeRadius() * 2,
                                           symmetric->getAftRadius() * 2);
        }
        else if (dynamic_cast<const QtRocket::ParallelStage*>(component) != nullptr ||
                 dynamic_cast<const QtRocket::PodSet*>(component) != nullptr)
        {
            size = component->getRadiusOffset();
        }
        else
        {
            size = component->getLength();
        }
    }
    else
    {
        for (const QtRocket::Test::ScaleDialogDiameter& d :
             QtRocket::Test::scaleDialogDiameters(rocket))
        {
            size = fixed ? QtRocket::MathUtil::max(size, d.diameter) : d.diameter;
        }
    }
    if (size < 0.001)
    {
        const QtRocket::Unit& unit =
            QtRocket::unitGroup(QtRocket::UnitGroupId::LENGTH).getDefaultUnit();
        size = unit.fromUnit(unit.round(unit.toUnit(0.1)));
    }
    return size;
}

/// What a case gave: the comparisons, and why there is none.
struct CaseRun
{
    std::string     problem;
    ScaleComparison comparison;
};

/// The before part of a case: the design loaded, settled and saved, its tabs and diameters
/// compared with OpenRocket's, the dialog's initial size with the file's.
void compareBefore(const ScaleDialogCase& scaleCase, Rocket& rocket,
                   const std::vector<RocketComponent*>& selection, CaseRun& run)
{
    if (selection.size() != 1)
    {
        const std::vector<QtRocket::Test::ScaleDialogDiameter> ours =
            QtRocket::Test::scaleDialogDiameters(rocket);
        bool same = ours.size() == scaleCase.diameters.size();
        for (std::size_t i = 0; same && i < ours.size(); ++i)
        {
            same = ours[i].path == scaleCase.diameters[i].path &&
                   ours[i].diameter == scaleCase.diameters[i].diameter;
        }
        if (!same)
        {
            run.comparison.report += "the diameters differ from OpenRocket's\n";
        }
    }
    if (const double size = initialSize(rocket, selection, false);
        size != scaleCase.states.front().from)
    {
        run.comparison.report += std::format("OpenRocket's initial size {} is not {}\n",
                                             scaleCase.states.front().from, size);
    }
    if (const double size = initialSize(rocket, selection, true);
        size != scaleCase.fixedInitialSize)
    {
        run.comparison.report += std::format("the initial size of fix 71 {} is not {}\n",
                                             scaleCase.fixedInitialSize, size);
    }
}

/// Scales the design as the dialog's Scale button does, without its undo item.
void scaleAsTheDialog(const ScaleDialogCase& scaleCase, Rocket& rocket,
                      const std::vector<RocketComponent*>& selection)
{
    if (!scaleCase.scales())
    {
        return;
    }
    const QtRocket::Test::ScaleDialogState& state = scaleCase.finalState();
    rocket.enableEvents(false);
    ComponentScaler::scaleDesign(rocket, scaleCase.scope(), selection, state.multiplier,
                                 state.scaleMass.selected, state.scaleOffsets.selected);
    rocket.enableEvents(true);
    rocket.fireComponentChangeEvent(QtRocket::ComponentChangeEvent::kAeromassChange);
}

/// The paths of the fin sets a case's scale covers (none for Cancel or a multiplier of 1).
[[nodiscard]] std::vector<QtRocket::Test::GuiComponentPath> scaledFinSets(
    const ScaleDialogCase& scaleCase, Rocket& rocket,
    const std::vector<RocketComponent*>& selection)
{
    std::vector<QtRocket::Test::GuiComponentPath> paths;
    if (!scaleCase.scales() || ComponentScaler::isIdentity(scaleCase.finalState().multiplier))
    {
        return paths;
    }
    for (const RocketComponent* component :
         ComponentScaler::components(rocket, scaleCase.scope(), selection))
    {
        if (dynamic_cast<const QtRocket::FinSet*>(component) != nullptr)
        {
            paths.push_back(QtRocket::Test::guiComponentPathOf(*component));
        }
    }
    return paths;
}

[[nodiscard]] CaseRun runCase(const ScaleDialogCase& scaleCase)
{
    CaseRun                                   run;
    Result<QtRocket::Test::LoadedScaleDesign> design =
        QtRocket::Test::loadScaleDialogDesign(scaleCase);
    if (!design)
    {
        run.problem = design.error().toString();
        return run;
    }
    OpenRocketDocument&                         document = *design->loaded.document;
    Rocket&                                     rocket   = document.getRocket();
    const Result<std::vector<RocketComponent*>> selection =
        QtRocket::Test::scaleDialogSelection(rocket, scaleCase);
    const Result<std::string> before =
        QtRocket::Test::scaleDialogSave(document, design->environment->preferences());
    if (!selection || !before)
    {
        run.problem = !selection ? selection.error().toString() : before.error().toString();
        return run;
    }
    const std::vector<QtRocket::Test::ScaleDialogFinTab> finsBefore =
        QtRocket::Test::scaleDialogFinTabs(rocket);
    compareBefore(scaleCase, rocket, *selection, run);
    const std::vector<QtRocket::Test::GuiComponentPath> scaled =
        scaledFinSets(scaleCase, rocket, *selection);
    scaleAsTheDialog(scaleCase, rocket, *selection);
    const Result<std::string> after =
        QtRocket::Test::scaleDialogSave(document, design->environment->preferences());
    if (!after)
    {
        run.problem = after.error().toString();
        return run;
    }
    const ScaleComparison save = QtRocket::Test::compareScaledSave(scaleCase, *before, *after);
    run.comparison.lines       = save.lines;
    run.comparison.byValue     = save.byValue;
    run.comparison.expected    = save.expected;
    run.comparison.report += save.report;
    QtRocket::Test::compareScaledFinTabs(
        scaleCase, finsBefore, QtRocket::Test::scaleDialogFinTabs(rocket), scaled, run.comparison);
    return run;
}

/// The file's cases, or none after a failure that says why.
[[nodiscard]] const std::vector<ScaleDialogCase>& theCases()
{
    static const std::vector<ScaleDialogCase>      kNone;
    const Result<QtRocket::Test::ScaleDialogPins>& pins = QtRocket::Test::scaleDialogPins();
    if (!pins)
    {
        ADD_FAILURE() << pins.error().toString();
        return kNone;
    }
    return pins->cases;
}

/// What scaling the cases of a group gave.
struct GroupRun
{
    std::size_t     cases{0};
    ScaleComparison total;
    std::string     problems;
};

[[nodiscard]] GroupRun runGroup(const CaseGroup& group)
{
    GroupRun all;
    for (const ScaleDialogCase& scaleCase : theCases())
    {
        if (!inGroup(scaleCase.id, group))
        {
            continue;
        }
        const CaseRun run = runCase(scaleCase);
        ++all.cases;
        all.total.lines += run.comparison.lines;
        all.total.byValue += run.comparison.byValue;
        all.total.expected += run.comparison.expected;
        all.total.movedTabs += run.comparison.movedTabs;
        if (!run.problem.empty() || !run.comparison.report.empty())
        {
            all.problems += std::format("{}: {}{}", scaleCase.id, run.problem,
                                        run.problem.empty() ? "\n" + run.comparison.report : "\n");
        }
    }
    return all;
}

/// The differences kScaleSaveDifferences lists for the cases of @p group.
[[nodiscard]] std::size_t listedDifferences(const CaseGroup& group)
{
    return static_cast<std::size_t>(
        std::ranges::count_if(QtRocket::Test::kScaleSaveDifferences,
                              [&group](const QtRocket::Test::ScaleSaveDifference& d) {
                                  return inGroup(d.caseId, group);
                              }));
}

/// The problems of the entries of kScaleSaveDifferences: a case that is not in the file or does not
/// scale, an entry out of the file's order, a kind that is not its bug's.
[[nodiscard]] std::string differenceTableProblems()
{
    std::string problems;
    std::size_t lastCase = 0;
    int         lastLine = 0;
    for (const QtRocket::Test::ScaleSaveDifference& d : QtRocket::Test::kScaleSaveDifferences)
    {
        const auto found = std::ranges::find(theCases(), d.caseId, &ScaleDialogCase::id);
        if (found == theCases().end() || !found->scales())
        {
            problems += std::format("{}: not a case that scales\n", d.caseId);
            continue;
        }
        const auto index = static_cast<std::size_t>(found - theCases().begin());
        if (index < lastCase || (index == lastCase && d.line <= lastLine))
        {
            problems += std::format("{} line {}: out of order\n", d.caseId, d.line);
        }
        lastCase       = index;
        lastLine       = d.line;
        const bool tab = d.kind == QtRocket::Test::ScaleDifferenceKind::TAB_IN_PLACE;
        if (tab != (d.bug == QtRocket::Test::ScaleBug::BUG_67) || tab != d.scaled.empty())
        {
            problems += std::format("{} line {}: not a difference of {}\n", d.caseId, d.line,
                                    QtRocket::Test::scaleBugName(d.bug));
        }
    }
    return problems;
}

/// The cases whose dialog is not OpenRocket's "Scale design" as every case has it, or whose click
/// did not fire what Java's Scale and Cancel fire: Scale two AEROMASS_CHANGE events of the rocket
/// (Rocket.enableEvents(true), then the dialog's own), Cancel none.
[[nodiscard]] std::string dialogProblems()
{
    std::string problems;
    for (const ScaleDialogCase& c : theCases())
    {
        const bool window = c.title == "Scale design" && c.modality == "APPLICATION_MODAL" &&
                            c.closeOperation == "DISPOSE_ON_CLOSE" && c.defaultButton == "Scale" &&
                            c.escape == "escape:WINDOW_CLOSING";
        const std::size_t events = c.scales() ? 2 : 0;
        const bool        fired =
            c.events.size() == events &&
            std::ranges::all_of(c.events, [](const QtRocket::Test::ScaleDialogEvent& e) {
                return e.type == QtRocket::ComponentChangeEvent::kAeromassChange;
            });
        if (!window || !fired || c.walk.size() != 16)
        {
            problems += c.id + "\n";
        }
    }
    return problems;
}

/// A case's design loaded and settled with its save, for the tests of the comparisons.
struct SavedDesign
{
    QtRocket::Test::LoadedScaleDesign design;
    std::string                       save;
};

[[nodiscard]] std::optional<SavedDesign> savedDesign(const ScaleDialogCase& scaleCase)
{
    Result<QtRocket::Test::LoadedScaleDesign> design =
        QtRocket::Test::loadScaleDialogDesign(scaleCase);
    if (!design)
    {
        ADD_FAILURE() << design.error().toString();
        return std::nullopt;
    }
    const Result<std::string> save = QtRocket::Test::scaleDialogSave(
        *design->loaded.document, design->environment->preferences());
    if (!save)
    {
        ADD_FAILURE() << save.error().toString();
        return std::nullopt;
    }
    return SavedDesign{.design = std::move(*design), .save = *save};
}

/// The first case of the file alone, as a document the reader takes.
[[nodiscard]] nlohmann::json firstCaseDocument()
{
    Result<nlohmann::json> document =
        QtRocket::Test::loadGoldenJson(QtRocket::Test::scaleDialogPinsFile());
    if (!document)
    {
        ADD_FAILURE() << document.error().toString();
        return nlohmann::json::object();
    }
    const nlohmann::json first = (*document)["cases"][0];
    (*document)["cases"]       = nlohmann::json::array({first});
    return *document;
}

/// The error message of reading @p document, or "read" when the reader takes it.
[[nodiscard]] std::string readingError(const nlohmann::json& document)
{
    const Result<QtRocket::Test::ScaleDialogPins> pins =
        QtRocket::Test::parseScaleDialogPins(document);
    if (pins)
    {
        return "read";
    }
    EXPECT_EQ(pins.error().code, QtRocket::ErrorCode::PARSE);
    return pins.error().message;
}

/// Compares @p scaleCase with its design left unscaled: every change of OpenRocket's is missing,
/// the listed tab of bug 67 (line 258 of ex-airstart-x2) is not in place, and neither are the tabs
/// of the records.
void expectReportsOfAnUnscaledDesign(const ScaleDialogCase& scaleCase)
{
    const std::optional<SavedDesign> saved = savedDesign(scaleCase);
    if (!saved)
    {
        return;
    }
    const ScaleComparison unscaled =
        QtRocket::Test::compareScaledSave(scaleCase, saved->save, saved->save);
    EXPECT_EQ(unscaled.lines, scaleCase.changes.size());
    const QtRocket::Test::ScaleDialogLineChange& first = scaleCase.changes.front();
    EXPECT_NE(unscaled.report.find(std::format("{} {}: OpenRocket '{}', QtRocket no change\n",
                                               first.sign, first.line, first.text)),
              std::string::npos)
        << unscaled.report;
    EXPECT_NE(unscaled.report.find("line 258 (bug 67): OpenRocket"), std::string::npos)
        << unscaled.report;
    ScaleComparison                                      tabs;
    const std::vector<QtRocket::Test::ScaleDialogFinTab> before =
        QtRocket::Test::scaleDialogFinTabs(saved->design.loaded.document->getRocket());
    std::vector<QtRocket::Test::GuiComponentPath> scaled;
    scaled.reserve(before.size());
    for (const QtRocket::Test::ScaleDialogFinTab& tab : before)
    {
        scaled.push_back(tab.path);
    }
    QtRocket::Test::compareScaledFinTabs(scaleCase, before, before, scaled, tabs);
    EXPECT_EQ(tabs.movedTabs, 1U);
    EXPECT_NE(tabs.report.find("after (bug 67: the tab in place)"), std::string::npos)
        << tabs.report;
}

/// Scales the cases of @p group and compares them with OpenRocket's (a named function, so that a
/// test that calls it stays a test of gtest's macros alone).
void expectTheScalesOf(const CaseGroup& group)
{
    const GroupRun all = runGroup(group);
    EXPECT_EQ(all.problems, "");
    EXPECT_EQ(all.cases, group.cases);
    EXPECT_EQ(all.total.lines, group.changedLines);
    EXPECT_EQ(all.total.byValue, 0U);
    EXPECT_EQ(all.total.expected, listedDifferences(group));
    EXPECT_EQ(all.total.movedTabs, group.movedTabs);
}

TEST(ComponentScalerGolden, TheFileHoldsTheCasesOfTheOpenRocketOfTheGoldens)
{
    const Result<QtRocket::Test::ScaleDialogPins>& pins = QtRocket::Test::scaleDialogPins();
    ASSERT_TRUE(pins.has_value()) << pins.error().toString();
    const auto manifest = QtRocket::Test::loadGoldenManifest();
    ASSERT_TRUE(manifest.has_value()) << manifest.error().toString();
    EXPECT_EQ(pins->commit, manifest->openrocketCommit);
    EXPECT_EQ(pins->cases.size(), kCases);
}

TEST(ComponentScalerGolden, EveryCaseBelongsToOneGroup)
{
    std::string strays;
    for (const ScaleDialogCase& scaleCase : theCases())
    {
        if (std::ranges::count_if(kGroups, [&scaleCase](const CaseGroup* group) {
                return inGroup(scaleCase.id, *group);
            }) != 1)
        {
            strays += scaleCase.id + "\n";
        }
    }
    EXPECT_EQ(strays, "");
}

TEST(ComponentScalerGolden, ScalesTheExamplesAsOpenRocketsDialog)
{
    expectTheScalesOf(kExamples);
}

TEST(ComponentScalerGolden, ScalesTheTestRocketsAndOtherDesignsAsOpenRocketsDialog)
{
    expectTheScalesOf(kOtherDesigns);
}

TEST(ComponentScalerGolden, ScalesTheSelectionsAndTheStepsAsOpenRocketsDialog)
{
    expectTheScalesOf(kSelections);
}

TEST(ComponentScalerGolden, ScalesFinsPodsMassesAndTubeFinsAsOpenRocketsDialog)
{
    expectTheScalesOf(kParts);
}

TEST(ComponentScalerGolden, TheListedDifferencesAreThoseOfTheFixedBugs)
{
    EXPECT_EQ(differenceTableProblems(), "");
}

TEST(ComponentScalerGolden, EveryDialogIsOpenRocketsScaleDesign)
{
    EXPECT_EQ(dialogProblems(), "");
    // Scaling by 100 % changes nothing, but Java's Scale fires its two events and leaves an undo
    // (OpenRocket bug 69, which the GUI's DesignScaling fixes).
    const ScaleDialogCase* identity = QtRocket::Test::scaleDialogCase("ex-simple-x1");
    ASSERT_NE(identity, nullptr);
    EXPECT_TRUE(identity->changes.empty());
    EXPECT_EQ(identity->events.size(), 2U);
    EXPECT_TRUE(identity->undoAfter.undoAvailable);
    EXPECT_FALSE(identity->undoAfter.saved);
}

TEST(ComponentScalerGolden, TheComparisonsReportWhatDiffers)
{
    const ScaleDialogCase* scaleCase = QtRocket::Test::scaleDialogCase("ex-airstart-x2");
    ASSERT_NE(scaleCase, nullptr);
    ASSERT_FALSE(scaleCase->changes.empty());
    expectReportsOfAnUnscaledDesign(*scaleCase);
}

TEST(ScaleDialogPinsReader, ReadsTheGeneratorsDocument)
{
    const nlohmann::json                          document = firstCaseDocument();
    const Result<QtRocket::Test::ScaleDialogPins> pins =
        QtRocket::Test::parseScaleDialogPins(document);
    ASSERT_TRUE(pins.has_value()) << pins.error().toString();
    ASSERT_EQ(pins->cases.size(), 1U);
    const ScaleDialogCase& c = pins->cases.front();
    EXPECT_EQ(c.id, "ex-3d-printable-x2");
    EXPECT_EQ(c.file, "data/examples/3D printable nose cone and fins.ork");
    ASSERT_EQ(c.steps.size(), 2U);
    EXPECT_EQ(c.steps[0].kind, QtRocket::Test::ScaleDialogStepKind::MULTIPLIER);
    EXPECT_EQ(c.steps[0].value, "200");
    EXPECT_EQ(c.steps[0].text, "multiplier=200");
    EXPECT_EQ(c.steps[1].kind, QtRocket::Test::ScaleDialogStepKind::SCALE);
    EXPECT_TRUE(c.scales());
    EXPECT_EQ(c.scope(), ComponentScaler::Scope::ROCKET);
    EXPECT_EQ(c.finalState().multiplier, 2.0);
    EXPECT_EQ(c.finalState().multiplierText, "200");
    EXPECT_EQ(c.walk.front(),
              "LABEL Scale: tip=Select whether to scale the entire design or only "
              "the selected component");
    // OpenRocket's undo gives this design back as it was.
    EXPECT_TRUE(c.undone.has_value() && c.undone->empty());
}

TEST(ScaleDialogPinsReader, RefusesWhatTheGeneratorDoesNotWrite)
{
    const nlohmann::json document = firstCaseDocument();
    EXPECT_EQ(readingError(document), "read");
    nlohmann::json other   = document;
    other["schemaVersion"] = 2;
    EXPECT_NE(readingError(other).find("not the schema scale-dialog version 1"), std::string::npos);
    other                        = document;
    other["cases"][0]["walk"][0] = 1000;
    EXPECT_NE(readingError(other).find("no walk line 1000"), std::string::npos);
    other                      = document;
    other["cases"][0]["steps"] = nlohmann::json::array({"scale", "multiplier=200"});
    EXPECT_NE(readingError(other).find("scale or cancel is not the last step alone"),
              std::string::npos);
    other                         = document;
    other["cases"][0]["steps"][0] = "size=200";
    EXPECT_NE(readingError(other).find("not a step: 'size=200'"), std::string::npos);
    other = document;
    other["cases"][0]["states"].erase(1);
    EXPECT_NE(readingError(other).find("1 states for 2 steps"), std::string::npos);
    other                                      = document;
    other["cases"][0]["states"][1]["selected"] = "Whole rocket";
    EXPECT_NE(readingError(other).find("not a scope: 'Whole rocket'"), std::string::npos);
    other                           = document;
    other["cases"][0]["changes"][0] = nlohmann::json::array({"*", 1, "x"});
    EXPECT_NE(readingError(other).find("not a change's sign: '*'"), std::string::npos);
    other = document;
    other["cases"][0].erase("fixedInitialSize");
    EXPECT_NE(readingError(other).find(R"(no member "fixedInitialSize")"), std::string::npos);
}

}  // namespace

// The reference of the GUI's scenario of the Design tab (schema version 4:
// tests/data/goldens/gui/design-tab-edits/, kGuiDesignTabScenario), written by
// tools/openrocket-gui-reference: OpenRocket's real configuration dialog with its Appearance tab,
// the material combo's custom material dialog and the fin editor's Scale Fin, and the Design
// tab's Select same colour, Scale (ScaleDialog), the Materials preference page
// (MaterialEditPanel), View settings (DisplaySettingsDialog) and Save decal images
// (ExportDecalSelectionDialog, the save chooser and OverwritePrompter) run scenario.json on a
// virtual display after OpenRocket's start-up with the bundled motors and component presets, every
// dialog answered inside its modal loop, and save the design; see GoldenGuiReference.h. The GUI's
// exit test DesignTabExitGolden drives the same scenario through QtRocket's GUI and compares with
// the reference; this file checks, without a GUI, that the reference stays usable, as
// simulations_reference_golden_tests.cpp does for version 3:
//
// - the scenario is well formed, opens the simulations reference's save, covers the Design tab
//   of plan 12.6 E3 and chooses decal images of the repository, and state.json is the record of
//   exactly this scenario and this input, made with the OpenRocket, the preset database and the
//   start-up of the other references; every record holds its tree, whose digest is its digest;
// - every step of the Design tab changes what it is for, a cancelled one nothing, none changes
//   the simulations, the Materials page leaves the design's undo, redo and saved state as they
//   were (bug 85), and every question of a step is one its answer answers, in the order they
//   open, the file choosers with the answers' files;
// - the archive holds the design, the decal images (each byte for byte its copy in the scenario's
//   directory and the fixture the scenario chose: neither named preview.png, bug 94, nor two of one
//   base name, bug 66) and the thrust curves of the design's motors, and the exports wrote the
//   images' bytes;
// - QtRocket loads the input into the tree, the simulations, the materials and the display
//   settings the open step recorded, and the saved design (rocket.ork) without warnings into the
//   state OpenRocket's own load gives (designFileState(), line for line: the appearances with
//   their decals, the materials, the document materials and the decal images), with OpenRocket's
//   masses, centres of mass and length, the last record's simulations and its document display
//   preferences; the records' materials, default styles and display settings are values QtRocket
//   stores in the same text;
// - the records of the tool's fixes of OpenRocket's bugs 6, 64 and 68 are those
//   kGuiDesignTabToolFixes lists, each where its rule puts it.
// The reader of version 4 is checked on small scenarios (GuiScenarioReaderV4), and the comparison
// of another GUI's records with these (guiRecordDifferences()) on the records
// (GuiRecordComparisonV4).

#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <format>
#include <functional>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/GeneralRocketLoader.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/material/MaterialDatabase.h"
#include "QtRocket/material/MaterialStorage.h"
#include "QtRocket/preferences/DocumentPreferences.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "QtRocket/util/LineStyle.h"
#include "QtRocket/util/Sha256.h"
#include "QtRocket/util/Uuid.h"
#include "TestPaths.h"
#include "file/RocketLoaderTestSupport.h"
#include "file/openrocket/ComponentHandlerTestSupport.h"
#include "file/openrocket/DesignFileState.h"
#include "goldens/GoldenData.h"
#include "goldens/GoldenGuiReference.h"
#include "goldens/GuiReferenceEnvironment.h"
#include "unit/DefaultUnitsGuard.h"

namespace
{

using QtRocket::GeneralRocketLoader;
using QtRocket::LoadedDocument;
using QtRocket::Result;
using QtRocket::Test::DefaultUnitsGuard;
using QtRocket::Test::GuiAppearanceEdit;
using QtRocket::Test::GuiDesignTabState;
using QtRocket::Test::GuiMaterialsActionKind;
using QtRocket::Test::GuiQuestion;
using QtRocket::Test::GuiQuestionKind;
using QtRocket::Test::GuiReference;
using QtRocket::Test::GuiReferenceEnvironment;
using QtRocket::Test::GuiScenario;
using QtRocket::Test::GuiScenarioStep;
using QtRocket::Test::GuiSimulationState;
using QtRocket::Test::GuiStepKind;
using QtRocket::Test::GuiStepRecord;
using QtRocket::Test::kGuiDesignTabScenario;

/// The bytes of @p file; a test failure and none when it cannot be read.
[[nodiscard]] std::vector<std::byte> designFileBytes(const std::filesystem::path& file)
{
    Result<std::vector<std::byte>> bytes = QtRocket::readFile(file);
    if (!bytes)
    {
        ADD_FAILURE() << bytes.error().toString();
        return {};
    }
    return std::move(*bytes);
}

/// The SHA-256 of the bytes of @p file.
[[nodiscard]] std::string designFileSha256(const std::filesystem::path& file)
{
    return QtRocket::sha256Hex(designFileBytes(file));
}

[[nodiscard]] std::filesystem::path designScenarioDir()
{
    return QtRocket::Test::guiScenarioDir(kGuiDesignTabScenario);
}

[[nodiscard]] Result<GuiScenario> loadDesignTabScenario()
{
    return QtRocket::Test::parseGuiScenario(
        QtRocket::bytesToString(designFileBytes(designScenarioDir() / "scenario.json")));
}

[[nodiscard]] Result<GuiReference> loadReferenceOf(std::string_view scenario)
{
    return QtRocket::Test::parseGuiReference(QtRocket::bytesToString(
        designFileBytes(QtRocket::Test::guiScenarioDir(scenario) / "state.json")));
}

/// The scenario; a test failure and an empty one when it cannot be read.
[[nodiscard]] GuiScenario designTabScenario()
{
    Result<GuiScenario> scenario = loadDesignTabScenario();
    if (!scenario)
    {
        ADD_FAILURE() << scenario.error().toString();
        return {};
    }
    return std::move(*scenario);
}

/// The reference; a test failure and an empty one when it cannot be read.
[[nodiscard]] GuiReference designTabReference()
{
    Result<GuiReference> reference = loadReferenceOf(kGuiDesignTabScenario);
    if (!reference)
    {
        ADD_FAILURE() << reference.error().toString();
        return {};
    }
    return std::move(*reference);
}

[[nodiscard]] std::filesystem::path designSavedFile()
{
    return designScenarioDir() / "rocket.ork";
}

/// The file @p path names in the repository; a test failure and "" when it is no such path.
[[nodiscard]] std::filesystem::path designRepositoryFile(std::string_view path)
{
    const Result<std::filesystem::path> file = QtRocket::Test::guiRepositoryFile(path);
    if (!file)
    {
        ADD_FAILURE() << file.error().toString();
        return {};
    }
    return *file;
}

/// The design file the scenario's open step names; a test failure and "" when it names none.
[[nodiscard]] std::filesystem::path designOpenedFile(const GuiScenario& scenario)
{
    if (scenario.steps.empty() || scenario.steps.front().kind != GuiStepKind::OPEN)
    {
        ADD_FAILURE() << "the scenario opens no file";
        return {};
    }
    return designRepositoryFile(scenario.steps.front().file);
}

/// A design loaded by QtRocket in the environment of the references of versions 2 to 4.
struct DesignTabLoad
{
    GuiReferenceEnvironment environment{GuiReferenceEnvironment::Databases::BUNDLED};
    DefaultUnitsGuard       units;
    Result<LoadedDocument>  loaded;
    explicit DesignTabLoad(const std::filesystem::path& file)
      : loaded(GeneralRocketLoader(environment.get().context()).load(file))
    {
    }
    ~DesignTabLoad() = default;

    DesignTabLoad(const DesignTabLoad&)            = delete;
    DesignTabLoad& operator=(const DesignTabLoad&) = delete;
    DesignTabLoad(DesignTabLoad&&)                 = delete;
    DesignTabLoad& operator=(DesignTabLoad&&)      = delete;

    /// describeRocket() with no known id, as the records print the tree.
    [[nodiscard]] std::vector<std::string> tree()
    {
        return QtRocket::Test::describeRocket(loaded->document->getRocket(),
                                              environment.get().preferences(),
                                              std::set<QtRocket::Uuid>{});
    }
    /// The simulations as the records have them.
    [[nodiscard]] std::vector<GuiSimulationState> simulations()
    {
        return QtRocket::Test::guiSimulationStates(*loaded->document);
    }
    /// The document's materials as storable strings, in their order.
    [[nodiscard]] std::vector<std::string> documentMaterials() const
    {
        std::vector<std::string>         materials;
        const QtRocket::MaterialDatabase all =
            loaded->document->getDocumentMaterials().allMaterials();
        for (const QtRocket::Material& material : all)
        {
            materials.push_back(material.toStorableString());
        }
        return materials;
    }
    /// The document's 2D background and text colours as stored ("r,g,b"), nullopt when absent.
    [[nodiscard]] std::pair<std::optional<std::string>, std::optional<std::string>> display() const
    {
        const QtRocket::DocumentPreferences& preferences =
            loaded->document->getDocumentPreferences();
        const auto stored = [&preferences](std::string_view key) -> std::optional<std::string> {
            if (!preferences.contains(key))
            {
                return std::nullopt;
            }
            return preferences.getString(key, "");
        };
        return {stored(QtRocket::DocumentPreferences::kPref2DBackgroundColor),
                stored(QtRocket::DocumentPreferences::kPref2DTextColor)};
    }
};

/// The kinds of the scenario's steps by name.
[[nodiscard]] std::vector<std::string_view> designStepNamesOf(const GuiScenario& scenario)
{
    std::vector<std::string_view> names;
    names.reserve(scenario.steps.size());
    for (const GuiScenarioStep& step : scenario.steps)
    {
        names.push_back(QtRocket::Test::guiStepName(step.kind));
    }
    return names;
}

/// The kinds of the records by name.
[[nodiscard]] std::vector<std::string_view> designRecordNamesOf(const GuiReference& reference)
{
    std::vector<std::string_view> names;
    names.reserve(reference.steps.size());
    for (const GuiStepRecord& record : reference.steps)
    {
        names.push_back(QtRocket::Test::guiStepName(record.kind));
    }
    return names;
}

/// The records whose index is not their place, that hold no tree (version 4: every record holds
/// it) or whose tree digest is not that of their tree, as "<index> <what>".
[[nodiscard]] std::vector<std::string> recordsWithoutTheirTree(const GuiReference& reference)
{
    std::vector<std::string> wrong;
    for (std::size_t at = 0; at < reference.steps.size(); ++at)
    {
        const GuiStepRecord& record = reference.steps[at];
        if (record.index != at)
        {
            wrong.push_back(std::format("{} misplaced", at));
        }
        if (!record.tree)
        {
            wrong.push_back(std::format("{} tree missing", at));
        }
        else if (QtRocket::Test::guiTreeSha256(*record.tree) != record.treeSha256)
        {
            wrong.push_back(std::format("{} digest", at));
        }
    }
    return wrong;
}

/// The Design tab's state of @p record; an empty state when it has none (the records of version
/// 4 all have it: EveryRecordShowsTheTabs).
[[nodiscard]] GuiDesignTabState designStateOf(const GuiStepRecord& record)
{
    return record.designTab.value_or(GuiDesignTabState{});
}

/// Whether the step @p step is cancelled: its dialog's Cancel.
[[nodiscard]] bool isCancelledDesignStep(const GuiScenarioStep& step)
{
    return (step.scale && step.scale->button == "cancel") ||
           (step.customMaterial && step.customMaterial->button == "cancel") ||
           (step.viewSettings && step.viewSettings->button == "cancel") ||
           (step.exportDecals && step.exportDecals->button == "cancel");
}

/// Whether the record @p after shows the change a step of the Design tab is for after @p before
/// (the tool's checkDesignStep(), and the selection of Select same colour and the files of the
/// export): an appearance edit changes the tree or the default styles; a custom material's OK
/// changes the tree and the materials, its Cancel neither; a scale with Scale changes the tree,
/// with Cancel nothing; Select same colour changes the selection; View settings' OK changes the
/// display settings, its Cancel leaves the document's; an export's OK changes the exported files.
/// The Materials page is checked by its questions (its actions may end where they started: Revert
/// all) and by TheMaterialsPageLeavesTheDesignAsItWas.
[[nodiscard]] bool designStepChanges(const GuiScenarioStep& step, const GuiStepRecord& before,
                                     const GuiStepRecord& after)
{
    const GuiDesignTabState was       = designStateOf(before);
    const GuiDesignTabState is        = designStateOf(after);
    const bool              tree      = before.treeSha256 != after.treeSha256;
    const bool              cancelled = isCancelledDesignStep(step);
    const bool              materials =
        was.documentMaterials != is.documentMaterials || was.userMaterials != is.userMaterials;
    switch (step.kind)
    {
        case GuiStepKind::APPEARANCE:
            return tree || was.componentColors != is.componentColors ||
                   was.componentStyle != is.componentStyle;
        case GuiStepKind::ADD_CUSTOM_MATERIAL:
            return cancelled ? !tree && !materials : tree && materials;
        case GuiStepKind::SCALE:
        case GuiStepKind::SCALE_FIN:
            return tree != cancelled;
        case GuiStepKind::SELECT_SAME_COLOR:
            return before.selection != after.selection;
        case GuiStepKind::VIEW_SETTINGS:
            return cancelled ? was.documentBackground == is.documentBackground &&
                                   was.documentText == is.documentText
                             : was.documentBackground != is.documentBackground ||
                                   was.documentText != is.documentText ||
                                   was.applicationBackground != is.applicationBackground ||
                                   was.applicationText != is.applicationText;
        case GuiStepKind::EXPORT_DECALS:
            return (was.exportedFiles != is.exportedFiles) != cancelled;
        default:
            return true;
    }
}

/// The steps of the Design tab whose records do not change what the step is for
/// (designStepChanges()), as "step <n> (<kind>)".
[[nodiscard]] std::vector<std::string> wrongDesignSteps(const GuiScenario&  scenario,
                                                        const GuiReference& reference)
{
    std::vector<std::string> wrong;
    const std::size_t        steps = std::min(scenario.steps.size(), reference.steps.size());
    for (std::size_t at = 1; at < steps; ++at)
    {
        const GuiScenarioStep& step = scenario.steps[at];
        if (QtRocket::Test::isGuiDesignStep(step.kind) &&
            !designStepChanges(step, reference.steps[at - 1], reference.steps[at]))
        {
            wrong.push_back(
                std::format("step {} ({})", at, QtRocket::Test::guiStepName(step.kind)));
        }
    }
    return wrong;
}

/// The steps of the Design tab whose record's simulations are not those of the record before.
[[nodiscard]] std::vector<std::size_t> designStepsChangingTheSimulations(
    const GuiScenario& scenario, const GuiReference& reference)
{
    std::vector<std::size_t> changing;
    const std::size_t        steps = std::min(scenario.steps.size(), reference.steps.size());
    for (std::size_t at = 1; at < steps; ++at)
    {
        if (QtRocket::Test::isGuiDesignStep(scenario.steps[at].kind) &&
            reference.steps[at].simulations != reference.steps[at - 1].simulations)
        {
            changing.push_back(at);
        }
    }
    return changing;
}

/// The Materials page steps whose record changes the tree, the Undo and Redo items or the saved
/// state (bug 85: OpenRocket's page fires a mass change after every action; QtRocket's changes
/// nothing of the design but the materials its components use, which these steps leave alone).
[[nodiscard]] std::vector<std::size_t> materialsStepsChangingTheDesign(
    const GuiScenario& scenario, const GuiReference& reference)
{
    std::vector<std::size_t> changing;
    const std::size_t        steps = std::min(scenario.steps.size(), reference.steps.size());
    for (std::size_t at = 1; at < steps; ++at)
    {
        const GuiStepRecord& before = reference.steps[at - 1];
        const GuiStepRecord& after  = reference.steps[at];
        if (scenario.steps[at].kind == GuiStepKind::MATERIALS &&
            (before.treeSha256 != after.treeSha256 || before.undo != after.undo ||
             before.redo != after.redo || before.saved != after.saved))
        {
            changing.push_back(at);
        }
    }
    return changing;
}

/// @p names joined by blanks, in brackets.
[[nodiscard]] std::string designJoinedNames(std::span<const std::string_view> names)
{
    std::string text;
    for (const std::string_view name : names)
    {
        text += std::format("{}{}", text.empty() ? "" : " ", name);
    }
    return "[" + text + "]";
}

/// The kinds of @p questions by name.
[[nodiscard]] std::vector<std::string_view> designQuestionNamesOf(
    std::span<const GuiQuestion> questions)
{
    std::vector<std::string_view> names;
    names.reserve(questions.size());
    for (const GuiQuestion& question : questions)
    {
        names.push_back(QtRocket::Test::guiQuestionName(question.kind));
    }
    return names;
}

/// The names of @p kinds.
[[nodiscard]] std::vector<std::string_view> designQuestionKindNames(
    std::span<const GuiQuestionKind> kinds)
{
    std::vector<std::string_view> names;
    names.reserve(kinds.size());
    for (const GuiQuestionKind kind : kinds)
    {
        names.push_back(QtRocket::Test::guiQuestionName(kind));
    }
    return names;
}

/// The records whose questions are not those the answer of their step asks, in the order they
/// open (guiDesignStepQuestions() for a step of the Design tab, guiSimulationStepQuestions() for
/// one of the simulations tab, none for another), as "step <n>: <asked> instead of <answered>".
[[nodiscard]] std::vector<std::string> wrongDesignQuestionOrders(const GuiScenario&  scenario,
                                                                 const GuiReference& reference)
{
    std::vector<std::string> wrong;
    const std::size_t        steps = std::min(scenario.steps.size(), reference.steps.size());
    for (std::size_t at = 0; at < steps; ++at)
    {
        const GuiScenarioStep&             step = scenario.steps[at];
        const std::vector<GuiQuestionKind> answered =
            QtRocket::Test::isGuiDesignStep(step.kind)
                ? QtRocket::Test::guiDesignStepQuestions(step)
                : QtRocket::Test::guiSimulationStepQuestions(step);
        const std::vector<std::string_view> expected = designQuestionKindNames(answered);
        const std::vector<std::string_view> asked =
            designQuestionNamesOf(reference.steps[at].questions);
        if (expected != asked)
        {
            wrong.push_back(std::format("step {}: {} instead of {}", at, designJoinedNames(asked),
                                        designJoinedNames(expected)));
        }
    }
    return wrong;
}

/// The files the file choosers of the records chose (the textures' Select file), in the order of
/// the steps.
[[nodiscard]] std::vector<std::string> designChosenFiles(const GuiReference& reference)
{
    std::vector<std::string> files;
    for (const GuiStepRecord& record : reference.steps)
    {
        for (const GuiQuestion& question : record.questions)
        {
            if (question.kind == GuiQuestionKind::OPEN_FILE && question.file)
            {
                files.push_back(*question.file);
            }
        }
    }
    return files;
}

/// The records that do not show all three tabs and the Design tab's state: the Motors &
/// Configuration tab with its three sub-tabs, the simulations tab with a row per simulation, the
/// Design tab's state, and the window on its design tab (the scenario never leaves it).
[[nodiscard]] std::vector<std::size_t> designRecordsWithoutTheTabs(const GuiReference& reference)
{
    std::vector<std::size_t> without;
    for (const GuiStepRecord& record : reference.steps)
    {
        const bool configuration =
            record.flightConfiguration && record.flightConfiguration->configTabs.size() == 3;
        const bool simulations = record.simulationsTab &&
                                 record.simulationsTab->rows.size() == record.simulations.size();
        if (!configuration || !simulations || !record.designTab || record.tab != "design")
        {
            without.push_back(record.index);
        }
    }
    return without;
}

/// The kinds of what @p edit does: "appearance:<field>", and with its side
/// "appearance:<field>:<side>".
void addAppearanceKinds(const GuiAppearanceEdit& edit, std::set<std::string>& kinds)
{
    kinds.insert("appearance:" + edit.field);
    if (!edit.side.empty())
    {
        kinds.insert(std::format("appearance:{}:{}", edit.field, edit.side));
    }
}

/// The kinds of the actions of a Materials page step ("materials:new", "materials:edit",
/// "materials:delete", "materials:revertAll:yes").
void addMaterialsKinds(const QtRocket::Test::GuiMaterialsAnswer& answer,
                       std::set<std::string>&                    kinds)
{
    for (const QtRocket::Test::GuiMaterialsAction& action : answer.actions)
    {
        switch (action.kind)
        {
            case GuiMaterialsActionKind::SELECT_ROW:
                kinds.insert("materials:select");
                break;
            case GuiMaterialsActionKind::NEW_MATERIAL:
                kinds.insert("materials:new");
                break;
            case GuiMaterialsActionKind::EDIT_MATERIAL:
                kinds.insert("materials:edit");
                break;
            case GuiMaterialsActionKind::DELETE_MATERIAL:
                kinds.insert("materials:delete");
                break;
            case GuiMaterialsActionKind::REVERT_ALL:
                kinds.insert("materials:revertAll:" + action.revertAll.button);
                break;
        }
    }
}

/// The kinds of an export step: "exportDecals:file" (one image saved as a file),
/// "exportDecals:directory" (several into a directory), and its overwrite answers
/// ("exportDecals:overwriteAll").
void addExportKinds(const QtRocket::Test::GuiExportDecalsAnswer& answer,
                    std::set<std::string>&                       kinds)
{
    if (answer.chooser && answer.chooser->button == "save")
    {
        kinds.insert("exportDecals:file");
    }
    if (answer.chooser && answer.chooser->button == "open")
    {
        kinds.insert("exportDecals:directory");
    }
    for (const QtRocket::Test::GuiConfirmAnswer& overwrite : answer.overwrite)
    {
        kinds.insert("exportDecals:" + overwrite.button);
    }
}

/// The kinds of the steps of @p scenario and of what their answers do, by name ("appearance",
/// "appearance:colorButton:inside", "cancelled scale", "addCustomMaterial:database",
/// "materials:revertAll:yes", "viewSettings:saveAsDefault", "exportDecals:overwriteAll", ...):
/// what the scenario covers.
[[nodiscard]] std::set<std::string> coveredDesignKinds(const GuiScenario& scenario)
{
    std::set<std::string> kinds;
    for (const GuiScenarioStep& step : scenario.steps)
    {
        const std::string name(QtRocket::Test::guiStepName(step.kind));
        kinds.insert(name);
        if (isCancelledDesignStep(step))
        {
            kinds.insert("cancelled " + name);
        }
        if (step.appearance)
        {
            addAppearanceKinds(*step.appearance, kinds);
        }
        if (step.customMaterial)
        {
            kinds.insert(step.customMaterial->addToDatabase.value_or(false)
                             ? "addCustomMaterial:database"
                             : "addCustomMaterial:document");
        }
        addMaterialsKinds(step.materials.value_or(QtRocket::Test::GuiMaterialsAnswer{}), kinds);
        for (const QtRocket::Test::GuiDisplayEdit& edit :
             step.viewSettings.value_or(QtRocket::Test::GuiDisplaySettingsAnswer{}).edits)
        {
            kinds.insert("viewSettings:" + edit.field);
        }
        addExportKinds(step.exportDecals.value_or(QtRocket::Test::GuiExportDecalsAnswer{}), kinds);
    }
    return kinds;
}

/// The scale questions of the records whose step scaled (its Scale button), as "<step kind>
/// scope=<id> multiplier=<m> from=<f> to=<t> mass=<b> offsets=<b>": what each scale applied.
[[nodiscard]] std::vector<std::string> appliedScales(const GuiScenario&  scenario,
                                                     const GuiReference& reference)
{
    std::vector<std::string> scales;
    const std::size_t        steps = std::min(scenario.steps.size(), reference.steps.size());
    for (std::size_t at = 0; at < steps; ++at)
    {
        const GuiScenarioStep& step = scenario.steps[at];
        if (!step.scale || step.scale->button != "scale")
        {
            continue;
        }
        for (const GuiQuestion& question : reference.steps[at].questions)
        {
            if (question.kind != GuiQuestionKind::SCALE)
            {
                continue;
            }
            const QtRocket::Test::GuiScaleDialogState& state = question.scaleAnswered;
            scales.push_back(std::format(
                "{} scope={} multiplier={} from={} to={} mass={} offsets={}",
                QtRocket::Test::guiStepName(step.kind), state.scope, state.multiplier, state.from,
                state.to, state.massEnabled && state.scaleMass, state.scaleOffsets));
        }
    }
    return scales;
}

/// The entries of the archive of @p reference that start with @p prefix ("decals/",
/// "thrustcurves/").
[[nodiscard]] std::vector<std::string> archiveEntriesIn(const GuiReference& reference,
                                                        std::string_view    prefix)
{
    std::vector<std::string> entries;
    std::ranges::copy_if(reference.archiveEntries, std::back_inserter(entries),
                         [prefix](const std::string& entry) { return entry.starts_with(prefix); });
    return entries;
}

/// The decal entries of @p reference whose SHA-256 is not that of the file of their name in the
/// scenario's directory, or that of the fixture of tests/data/decals of their file name (the file
/// the scenario's texture chose), as "<entry> <what>".
[[nodiscard]] std::vector<std::string> decalEntriesNotTheirFiles(const GuiReference& reference)
{
    std::vector<std::string> wrong;
    for (const std::string& entry : archiveEntriesIn(reference, "decals/"))
    {
        const auto digest = reference.archiveSha256.find(entry);
        if (digest == reference.archiveSha256.end())
        {
            wrong.push_back(entry + " has no digest");
            continue;
        }
        const std::filesystem::path copy =
            designScenarioDir() / QtRocket::pathFromUtf8(entry).relative_path();
        if (designFileSha256(copy) != digest->second)
        {
            wrong.push_back(entry + " differs from its copy");
        }
        const std::filesystem::path fixture =
            QtRocket::Test::testDataDir() / "decals" / QtRocket::pathFromUtf8(entry).filename();
        if (designFileSha256(fixture) != digest->second)
        {
            wrong.push_back(entry + " differs from the fixture");
        }
    }
    return wrong;
}

/// The decal image of @p reference's archive whose bytes the exported @p file holds (the entry's
/// SHA-256, and the size of its copy in the scenario's directory), as its entry ("decals/
/// small.png"), or "none".
[[nodiscard]] std::string exportedImageOf(const GuiReference&                    reference,
                                          const QtRocket::Test::GuiExportedFile& file)
{
    for (const std::string& entry : archiveEntriesIn(reference, "decals/"))
    {
        const auto                  digest = reference.archiveSha256.find(entry);
        const std::filesystem::path copy =
            designScenarioDir() / QtRocket::pathFromUtf8(entry).relative_path();
        if (digest != reference.archiveSha256.end() && digest->second == file.sha256 &&
            designFileBytes(copy).size() == file.size)
        {
            return entry;
        }
    }
    return "none";
}

/// The files of the exports' records that hold no decal image of the archive, as "<file> of step
/// <n>".
[[nodiscard]] std::vector<std::string> exportedFilesOfNoImage(const GuiReference& reference)
{
    std::vector<std::string> wrong;
    for (const GuiStepRecord& record : reference.steps)
    {
        for (const QtRocket::Test::GuiExportedFile& file : designStateOf(record).exportedFiles)
        {
            if (exportedImageOf(reference, file) == "none")
            {
                wrong.push_back(std::format("{} of step {}", file.file, record.index));
            }
        }
    }
    return wrong;
}

/// The user-defined materials after step @p step of @p reference; a test failure and none when
/// the reference has no such step.
[[nodiscard]] std::vector<std::string> userMaterialsAfter(const GuiReference& reference,
                                                          std::size_t         step)
{
    if (step >= reference.steps.size())
    {
        ADD_FAILURE() << "the reference has no step " << step;
        return {};
    }
    return designStateOf(reference.steps[step]).userMaterials;
}

/// The files of the export directory after step @p step of @p reference with the decal images
/// they hold, as "<file> <image>" (exportedImageOf()); a test failure and none when the reference
/// has no such step.
[[nodiscard]] std::vector<std::string> exportedImagesAfter(const GuiReference& reference,
                                                           std::size_t         step)
{
    if (step >= reference.steps.size())
    {
        ADD_FAILURE() << "the reference has no step " << step;
        return {};
    }
    std::vector<std::string> images;
    for (const QtRocket::Test::GuiExportedFile& file :
         designStateOf(reference.steps[step]).exportedFiles)
    {
        images.push_back(file.file + " " + exportedImageOf(reference, file));
    }
    return images;
}

/// The fixes the records list, as "<step> bug <n>".
[[nodiscard]] std::vector<std::string> designRecordedToolFixes(const GuiReference& reference)
{
    std::vector<std::string> fixes;
    for (const GuiStepRecord& record : reference.steps)
    {
        for (const QtRocket::Test::GuiRecordedToolFix& fix : record.toolFixes)
        {
            fixes.push_back(std::format("{} bug {}{}", record.index, fix.bug,
                                        fix.fix.empty() ? " (no text)" : ""));
        }
    }
    std::ranges::sort(fixes);
    return fixes;
}

/// The fixes kGuiDesignTabToolFixes lists for the scenario, as "<step> bug <n>".
[[nodiscard]] std::vector<std::string> listedDesignToolFixes()
{
    std::vector<std::string> fixes;
    for (const QtRocket::Test::GuiDesignToolFix& fix : QtRocket::Test::kGuiDesignTabToolFixes)
    {
        for (std::size_t step = fix.first;
             fix.scenario == kGuiDesignTabScenario && step <= fix.last; ++step)
        {
            fixes.push_back(std::format("{} bug {}", step, fix.bug));
        }
    }
    std::ranges::sort(fixes);
    return fixes;
}

/// The records that list the fix of bug @p bug.
[[nodiscard]] std::vector<std::size_t> recordsWithFix(const GuiReference& reference, int bug)
{
    std::vector<std::size_t> records;
    for (const GuiStepRecord& record : reference.steps)
    {
        if (std::ranges::any_of(
                record.toolFixes,
                [bug](const QtRocket::Test::GuiRecordedToolFix& fix) { return fix.bug == bug; }))
        {
            records.push_back(record.index);
        }
    }
    return records;
}

/// The records where QtRocket enables File > Save decal images..., which OpenRocket keeps
/// disabled (the input has no decal image when the window opens: bug 64).
[[nodiscard]] std::vector<std::size_t> recordsWithTheExportEnabled(const GuiReference& reference)
{
    std::vector<std::size_t> records;
    for (const GuiStepRecord& record : reference.steps)
    {
        if (designStateOf(record).exportDecalsEnabled)
        {
            records.push_back(record.index);
        }
    }
    return records;
}

/// The undo item a scale of the scope @p scope is named after (ScaleDialog.undo.scaleRocket,
/// scaleComponents, scaleComponent).
[[nodiscard]] std::string_view scaleUndoText(std::string_view scope)
{
    if (scope == "rocket")
    {
        return "Undo (Scale rocket)";
    }
    return scope == "subselection" ? "Undo (Scale components)" : "Undo (Scale component)";
}

/// The records of bug 68's fix that are not those of a step that scaled (Edit > Scale, Scale Fin,
/// with Scale) and whose Undo item is not named after the scope the scale applied, as "step <n>".
[[nodiscard]] std::vector<std::string> misplacedScaleUndoFixes(const GuiScenario&  scenario,
                                                               const GuiReference& reference)
{
    std::vector<std::string> wrong;
    for (const std::size_t at : recordsWithFix(reference, 68))
    {
        if (at >= scenario.steps.size())
        {
            wrong.push_back(std::format("step {} (no such step)", at));
            continue;
        }
        const GuiStepRecord&   record = reference.steps[at];
        const GuiScenarioStep& step   = scenario.steps[at];
        const bool             scaled = step.scale.has_value() && step.scale->button == "scale" &&
                                        !record.questions.empty() &&
                                        record.questions.front().kind == GuiQuestionKind::SCALE;
        if (!scaled ||
            record.undo.text != scaleUndoText(record.questions.front().scaleAnswered.scope))
        {
            wrong.push_back(std::format("step {}", at));
        }
    }
    return wrong;
}

/// The records of bug 6's fix that are not those of an Undo or a Redo.
[[nodiscard]] std::vector<std::size_t> misplacedIgnitionFixesOfTheDesign(
    const GuiScenario& scenario, const GuiReference& reference)
{
    std::vector<std::size_t> wrong;
    for (const std::size_t at : recordsWithFix(reference, 6))
    {
        if (at >= scenario.steps.size() || (scenario.steps[at].kind != GuiStepKind::UNDO &&
                                            scenario.steps[at].kind != GuiStepKind::REDO))
        {
            wrong.push_back(at);
        }
    }
    return wrong;
}

/// The materials of the records (the document's and the user's) that QtRocket's
/// Material::fromStorableString() does not read back into the same text.
[[nodiscard]] std::vector<std::string> materialsQtRocketWritesOtherwise(
    const GuiReference& reference)
{
    std::set<std::string> wrong;
    for (const GuiStepRecord& record : reference.steps)
    {
        const GuiDesignTabState state = designStateOf(record);
        for (const std::vector<std::string>* const materials :
             {&state.documentMaterials, &state.userMaterials})
        {
            for (const std::string& text : *materials)
            {
                const Result<QtRocket::Material> material =
                    QtRocket::Material::fromStorableString(text, true);
                if (!material || material->toStorableString() != text)
                {
                    wrong.insert(text);
                }
            }
        }
    }
    return {wrong.begin(), wrong.end()};
}

/// The default styles of the records that QtRocket's preferences store in another text: each
/// colour parsed and stored with Preferences::setDefaultColor(), each line style with
/// setDefaultLineStyle(), and read back from their nodes; as "<node> <class>=<value>".
[[nodiscard]] std::vector<std::string> defaultStylesQtRocketStoresOtherwise(
    const GuiReference& reference)
{
    std::set<std::string> wrong;
    for (const GuiStepRecord& record : reference.steps)
    {
        const GuiDesignTabState       state = designStateOf(record);
        QtRocket::InMemoryPreferences preferences;
        for (const auto& [name, value] : state.componentColors)
        {
            const std::optional<QtRocket::Color> color =
                QtRocket::DocumentPreferences::parseColor(value);
            if (color)
            {
                preferences.setDefaultColor(name, *color);
            }
            if (!color || preferences.getInNode("componentColors", name) != value)
            {
                wrong.insert(std::format("componentColors {}={}", name, value));
            }
        }
        for (const auto& [name, value] : state.componentStyle)
        {
            const std::optional<QtRocket::LineStyle> style = QtRocket::lineStyleFromString(value);
            if (style)
            {
                preferences.setDefaultLineStyle(name, *style);
            }
            if (!style || preferences.getInNode("componentStyle", name) != value)
            {
                wrong.insert(std::format("componentStyle {}={}", name, value));
            }
        }
    }
    return {wrong.begin(), wrong.end()};
}

/// The display settings of the records that are no colour QtRocket stores in the same text
/// (DocumentPreferences::parseColor(), stringifyColor()).
[[nodiscard]] std::vector<std::string> displayColoursQtRocketStoresOtherwise(
    const GuiReference& reference)
{
    std::set<std::string> wrong;
    for (const GuiStepRecord& record : reference.steps)
    {
        const GuiDesignTabState state = designStateOf(record);
        for (const std::optional<std::string>& value :
             {state.documentBackground, state.documentText, state.applicationBackground,
              state.applicationText})
        {
            if (!value)
            {
                continue;
            }
            const std::optional<QtRocket::Color> color =
                QtRocket::DocumentPreferences::parseColor(*value);
            if (!color || QtRocket::DocumentPreferences::stringifyColor(*color) != *value)
            {
                wrong.insert(*value);
            }
        }
    }
    return {wrong.begin(), wrong.end()};
}

// ================================================================================== the files

TEST(DesignTabReferenceGolden, TheScenarioIsWellFormed)
{
    const Result<GuiScenario> loaded = loadDesignTabScenario();
    ASSERT_TRUE(loaded.has_value()) << loaded.error().toString();
    EXPECT_EQ(loaded->schemaVersion, 4);
    EXPECT_FALSE(loaded->title.empty());
    ASSERT_FALSE(loaded->steps.empty());
    EXPECT_EQ(loaded->steps.front().kind, GuiStepKind::OPEN);
    EXPECT_TRUE(std::filesystem::is_regular_file(designOpenedFile(*loaded)));
    // It ends with the save: the file chooser of Save as, after the design information dialog.
    EXPECT_EQ(loaded->steps.back().kind, GuiStepKind::CHOOSE_FILE);
    // The textures' Select file chooses the fixtures of tests/data/decals, of two base names
    // (bug 66) and neither named preview.png (bug 94).
    EXPECT_EQ(
        QtRocket::Test::guiScenarioAnswerFiles(*loaded),
        (std::vector<std::string>{"tests/data/decals/small.png", "tests/data/decals/pattern.gif"}));
}

TEST(DesignTabReferenceGolden, TheScenarioCoversTheDesignTab)
{
    // Plan 12.6 E3: appearance edits (a colour through the chooser, the line style, the
    // default-style toggle, Save as default style, paint, shine and opacity, outside and inside,
    // two decal images on two components), Select same colour, Scale (a selection by 150 % with
    // mass and offsets, the rocket from-to, a Cancel) and Scale Fin, a custom material in the
    // document and in the database, the Materials page's New, Edit, Delete and Revert all, View
    // settings with Save as Default and a Cancel, Save decal images (one image, then both into
    // the same directory with Overwrite all: here each image under the other's file name first),
    // Undo, Redo, Save as.
    const std::set<std::string> kinds = coveredDesignKinds(designTabScenario());
    for (const std::string_view kind : {"edit",
                                        "ok",
                                        "appearance:colorDefault",
                                        "appearance:figureColorButton",
                                        "appearance:LineStyle",
                                        "appearance:saveAsDefault",
                                        "appearance:materialDefault:outside",
                                        "appearance:materialDefault:inside",
                                        "appearance:colorButton:outside",
                                        "appearance:colorButton:inside",
                                        "appearance:Shine",
                                        "appearance:Opacity",
                                        "appearance:chooseTextureBtn",
                                        "appearance:textureDropDown",
                                        "appearance:customInside",
                                        "appearance:edgesComboBox",
                                        "selectSameColor",
                                        "scale",
                                        "cancelled scale",
                                        "scaleFin",
                                        "addCustomMaterial:document",
                                        "addCustomMaterial:database",
                                        "materials:new",
                                        "materials:edit",
                                        "materials:delete",
                                        "materials:revertAll:yes",
                                        "viewSettings:color2DButton",
                                        "viewSettings:textColor2DButton",
                                        "viewSettings:saveAsDefault",
                                        "cancelled viewSettings",
                                        "exportDecals:file",
                                        "exportDecals:directory",
                                        "exportDecals:overwriteAll",
                                        "undo",
                                        "redo",
                                        "saveAs",
                                        "chooseFile"})
    {
        EXPECT_TRUE(kinds.contains(std::string(kind))) << kind;
    }
    // What the scales applied: the altimeter and the launch lug by 150 % with the explicit mass
    // values and the offsets, the rocket from 4.1 cm to 5 cm, the freeform fin set by 80 %.
    EXPECT_EQ(appliedScales(designTabScenario(), designTabReference()),
              (std::vector<std::string>{
                  "scale scope=selection multiplier=1.5 from=0.040999999999999995 "
                  "to=0.06149999999999999 mass=true offsets=true",
                  "scale scope=rocket multiplier=1.2195121951219514 from=0.040999999999999995 "
                  "to=0.05 mass=true offsets=true",
                  "scaleFin scope=selection multiplier=0.8 from=0.0853658536585366 "
                  "to=0.06829268292682929 mass=true offsets=false"}));
}

TEST(DesignTabReferenceGolden, TheReferenceIsTheRecordOfThisScenario)
{
    const Result<GuiScenario>  loaded    = loadDesignTabScenario();
    const Result<GuiReference> reference = loadReferenceOf(kGuiDesignTabScenario);
    ASSERT_TRUE(loaded.has_value()) << loaded.error().toString();
    ASSERT_TRUE(reference.has_value()) << reference.error().toString();
    EXPECT_EQ(reference->schemaVersion, 4);
    EXPECT_EQ(reference->scenarioFile, "scenario.json");
    EXPECT_EQ(reference->scenarioSha256, designFileSha256(designScenarioDir() / "scenario.json"))
        << "scenario.json changed after the reference was made: run "
           "tools/openrocket-gui-reference/generate.sh design-tab-edits";
    EXPECT_EQ(reference->scenarioTitle, loaded->title);
    EXPECT_EQ(reference->scenarioSteps, loaded->steps.size());
    EXPECT_EQ(designRecordNamesOf(*reference), designStepNamesOf(*loaded));
    // The input as it was when the reference was made.
    ASSERT_FALSE(loaded->steps.empty());
    EXPECT_EQ(reference->inputFile, loaded->steps.front().file);
    EXPECT_EQ(reference->inputSha256, designFileSha256(designOpenedFile(*loaded)))
        << "the scenario's design file changed after the reference was made";
}

TEST(DesignTabReferenceGolden, TheInputIsTheSaveOfTheSimulationsReference)
{
    // generate.sh runs the scenario after simulations, whose save it opens: the input is the
    // document of that reference's archive, byte for byte, with the same motors.
    const GuiReference         reference = designTabReference();
    const Result<GuiReference> input     = loadReferenceOf(QtRocket::Test::kGuiSimulationsScenario);
    ASSERT_TRUE(input.has_value()) << input.error().toString();
    EXPECT_EQ(reference.inputFile, "tests/data/goldens/gui/simulations/rocket.ork");
    const auto document = input->archiveSha256.find("rocket.ork");
    ASSERT_NE(document, input->archiveSha256.end());
    EXPECT_EQ(reference.inputSha256, document->second);
    EXPECT_EQ(archiveEntriesIn(reference, "thrustcurves/"),
              archiveEntriesIn(*input, "thrustcurves/"));
}

TEST(DesignTabReferenceGolden, TheReferenceComesFromTheOpenRocketOfTheGoldens)
{
    // The OpenRocket of the goldens' manifest, after the start-up of the simulations reference
    // (whose SimulationsReferenceGolden checks it against the manifest's preset database and the
    // databases QtRocket bundles).
    const GuiReference         reference = designTabReference();
    const Result<GuiReference> input     = loadReferenceOf(QtRocket::Test::kGuiSimulationsScenario);
    ASSERT_TRUE(input.has_value()) << input.error().toString();
    const auto manifest = QtRocket::Test::loadGoldenManifest();
    ASSERT_TRUE(manifest.has_value()) << manifest.error().toString();
    EXPECT_EQ(reference.openRocketCommit, manifest->openrocketCommit);
    EXPECT_EQ(reference.openRocketVersion, manifest->openrocketVersion);
    EXPECT_EQ(reference.presetDatabaseCommit, input->presetDatabaseCommit);
    EXPECT_FALSE(reference.dirty);
    EXPECT_TRUE(reference.javaVersion.starts_with("17."));
    EXPECT_EQ(reference.startup.motorSets, input->startup.motorSets);
    EXPECT_EQ(reference.startup.motors, input->startup.motors);
    EXPECT_EQ(reference.startup.presets, input->startup.presets);
}

TEST(DesignTabReferenceGolden, TheArchiveHoldsTheDesignItsDecalImagesAndItsThrustCurves)
{
    const GuiReference reference = designTabReference();
    EXPECT_EQ(reference.referenceFile, "rocket.ork");
    EXPECT_EQ(reference.savedAs, "rocket.ork");
    ASSERT_FALSE(reference.archiveEntries.empty());
    EXPECT_EQ(reference.archiveEntries.front(), "rocket.ork");
    std::set<std::string> digested;
    for (const auto& [entry, sha256] : reference.archiveSha256)
    {
        digested.insert(entry);
    }
    EXPECT_EQ(digested, std::set<std::string>(reference.archiveEntries.begin(),
                                              reference.archiveEntries.end()));
    const auto document = reference.archiveSha256.find("rocket.ork");
    ASSERT_NE(document, reference.archiveSha256.end());
    EXPECT_EQ(document->second, designFileSha256(designSavedFile()));
    // The two images, of two base names and no preview.png (bugs 66 and 94), then the thrust
    // curves of the two motors; no preview (the tool's Save as writes none).
    EXPECT_EQ(archiveEntriesIn(reference, "decals/"),
              (std::vector<std::string>{"decals/pattern.gif", "decals/small.png"}));
    EXPECT_EQ(archiveEntriesIn(reference, "thrustcurves/").size(), 2U);
    EXPECT_EQ(reference.archiveEntries.size(), 5U);
}

TEST(DesignTabReferenceGolden, TheDecalImagesAreCopiesOfTheChosenFiles)
{
    // The reference keeps the archive's rocket.ork as a plain file, whose loaders read the images
    // next to it: the scenario's directory holds them as decals/<name>, byte for byte the
    // fixtures the textures chose.
    EXPECT_EQ(decalEntriesNotTheirFiles(designTabReference()), std::vector<std::string>{});
}

TEST(DesignTabReferenceGolden, EveryRecordHoldsItsTree)
{
    const GuiReference reference = designTabReference();
    ASSERT_FALSE(reference.steps.empty());
    EXPECT_TRUE(reference.steps.front().saved);
    EXPECT_TRUE(reference.steps.back().saved);
    EXPECT_EQ(recordsWithoutTheirTree(reference), std::vector<std::string>{});
}

// ================================================================================ the steps

TEST(DesignTabReferenceGolden, EveryStepOfTheDesignTabChangesWhatItIsFor)
{
    // A step that changes nothing would also pass a GUI that does nothing; the tool refuses such
    // a scenario, and this guards the committed record. A cancelled one changes nothing, which is
    // what it checks.
    EXPECT_EQ(wrongDesignSteps(designTabScenario(), designTabReference()),
              std::vector<std::string>{});
}

TEST(DesignTabReferenceGolden, NoStepOfTheDesignTabChangesTheSimulations)
{
    EXPECT_EQ(designStepsChangingTheSimulations(designTabScenario(), designTabReference()),
              std::vector<std::size_t>{});
}

TEST(DesignTabReferenceGolden, TheMaterialsPageLeavesTheDesignAsItWas)
{
    // Bug 85: the scenario acts on the page while the design is modified and nothing can be
    // redone, where OpenRocket's mass change shows nothing.
    EXPECT_EQ(materialsStepsChangingTheDesign(designTabScenario(), designTabReference()),
              std::vector<std::size_t>{});
}

TEST(DesignTabReferenceGolden, TheMaterialsPagesActionsShowInTheirRecords)
{
    // The page's first visit (step 22) closes after New, Edit and Delete, so that its record holds
    // what Edit and Delete did: "Test foam" with the edited density, 0.06 g/cm3, and no "Temporary
    // cloth"; the second visit's Revert all (step 23) removes it.
    const GuiReference reference = designTabReference();
    EXPECT_EQ(userMaterialsAfter(reference, 21), std::vector<std::string>{});
    EXPECT_EQ(userMaterialsAfter(reference, 22),
              std::vector<std::string>{"BULK|Test foam|60.0|1.0E7|Foams"});
    EXPECT_EQ(userMaterialsAfter(reference, 23), std::vector<std::string>{});
}

TEST(DesignTabReferenceGolden, EveryQuestionBelongsToItsStep)
{
    const GuiScenario  scenario  = designTabScenario();
    const GuiReference reference = designTabReference();
    EXPECT_EQ(wrongDesignQuestionOrders(scenario, reference), std::vector<std::string>{});
    // The textures' file choosers chose the files of their answers.
    EXPECT_EQ(designChosenFiles(reference), QtRocket::Test::guiScenarioAnswerFiles(scenario));
}

TEST(DesignTabReferenceGolden, EveryRecordShowsTheTabs)
{
    EXPECT_EQ(designRecordsWithoutTheTabs(designTabReference()), std::vector<std::size_t>{});
}

TEST(DesignTabReferenceGolden, TheExportsWroteTheDesignsImages)
{
    // Every exported file is byte for byte one of the design's images. The two exports of one
    // image (steps 51 and 52) saved each under the other image's file name, so that the export of
    // both into that directory (step 53: OverwritePrompter asks for pattern.gif, the first, is
    // answered Overwrite all, and small.png is overwritten without a question) shows in both files:
    // after it each holds the image of its own name again.
    const GuiReference reference = designTabReference();
    EXPECT_EQ(exportedFilesOfNoImage(reference), std::vector<std::string>{});
    EXPECT_EQ(exportedImagesAfter(reference, 51),
              std::vector<std::string>{"pattern.gif decals/small.png"});
    EXPECT_EQ(
        exportedImagesAfter(reference, 52),
        (std::vector<std::string>{"pattern.gif decals/small.png", "small.png decals/pattern.gif"}));
    EXPECT_EQ(
        exportedImagesAfter(reference, 53),
        (std::vector<std::string>{"pattern.gif decals/pattern.gif", "small.png decals/small.png"}));
    ASSERT_FALSE(reference.steps.empty());
    EXPECT_EQ(exportedImagesAfter(reference, reference.steps.size() - 1),
              exportedImagesAfter(reference, 53));
}

// =========================================================================== the input design

TEST(DesignTabReferenceGolden, TheOpenStepGivesQtRocketsLoadOfTheInput)
{
    // The exit test opens the input through QtRocket's GUI: its tree, its simulations, its
    // materials and its display settings are those OpenRocket's open step recorded, with no
    // decal image and no user material.
    const GuiScenario  scenario  = designTabScenario();
    const GuiReference reference = designTabReference();
    ASSERT_FALSE(reference.steps.empty());
    const GuiStepRecord& open = reference.steps.front();
    ASSERT_TRUE(open.tree.has_value());
    DesignTabLoad load(designOpenedFile(scenario));
    ASSERT_TRUE(load.loaded.has_value()) << load.loaded.error().toString();
    EXPECT_EQ(QtRocket::Test::warningLines(load.loaded->warnings), "");
    EXPECT_EQ(load.tree(), open.tree.value_or(std::vector<std::string>{}));
    EXPECT_EQ(load.simulations(), open.simulations);
    const GuiDesignTabState state = designStateOf(open);
    EXPECT_EQ(load.documentMaterials(), state.documentMaterials);
    EXPECT_EQ(load.display(), std::pair(state.documentBackground, state.documentText));
    EXPECT_TRUE(load.loaded->document->getDecalList().empty());
    EXPECT_FALSE(state.exportDecalsEnabled);
    EXPECT_EQ(state.userMaterials, std::vector<std::string>{});
    EXPECT_TRUE(state.exportedFiles.empty());
}

// ================================================================================== the design

TEST(DesignTabReferenceGolden, TheSavedDesignLoadsWithoutWarnings)
{
    DesignTabLoad load(designSavedFile());
    ASSERT_TRUE(load.loaded.has_value()) << load.loaded.error().toString();
    EXPECT_EQ(QtRocket::Test::warningLines(load.loaded->warnings), "");
}

TEST(DesignTabReferenceGolden, TheSavedDesignLoadsIntoOpenRocketsState)
{
    // designFileState() holds every component's appearance with its decals, the materials, the
    // document materials and the decal images with their sizes, line for line.
    const GuiReference             reference = designTabReference();
    GuiReferenceEnvironment        environment(GuiReferenceEnvironment::Databases::BUNDLED);
    const std::vector<std::string> state =
        QtRocket::Test::designFileState(environment.get(), designSavedFile(),
                                        QtRocket::Test::StateDetail::WITH_DOCUMENT_PREFERENCES);
    const std::vector<std::string_view> expected(reference.loadedLines.begin(),
                                                 reference.loadedLines.end());
    EXPECT_EQ(QtRocket::Test::firstDifference(expected, state), "");
    EXPECT_FALSE(std::ranges::any_of(
        reference.loadedLines, [](const std::string& line) { return line.starts_with("W "); }));
}

TEST(DesignTabReferenceGolden, TheSavedDesignHasOpenRocketsMassesAndLength)
{
    const GuiReference reference = designTabReference();
    DesignTabLoad      load(designSavedFile());
    ASSERT_TRUE(load.loaded.has_value()) << load.loaded.error().toString();
    const std::vector<std::string_view> expected(reference.loadedNumbers.begin(),
                                                 reference.loadedNumbers.end());
    EXPECT_EQ(QtRocket::Test::wrongNumbers(
                  expected, QtRocket::Test::massAndLength(load.loaded->document->getRocket())),
              "");
}

TEST(DesignTabReferenceGolden, TheReloadIsTheSavedRocketButForWhatTheReloadChanges)
{
    const GuiReference reference = designTabReference();
    ASSERT_FALSE(reference.steps.empty());
    ASSERT_TRUE(reference.steps.back().tree.has_value());
    DesignTabLoad load(designSavedFile());
    ASSERT_TRUE(load.loaded.has_value()) << load.loaded.error().toString();
    std::string                    problems;
    const std::vector<std::string> reloaded = QtRocket::Test::guiReloadedTree(
        reference.steps.back().tree.value_or(std::vector<std::string>{}),
        QtRocket::Test::guiReloadChanges(kGuiDesignTabScenario), problems);
    EXPECT_EQ(problems, "");
    EXPECT_EQ(load.tree(), reloaded);
}

TEST(DesignTabReferenceGolden, TheReloadHasTheSimulationsAndTheDisplaySettingsOfTheLastRecord)
{
    const GuiReference reference = designTabReference();
    ASSERT_FALSE(reference.steps.empty());
    DesignTabLoad load(designSavedFile());
    ASSERT_TRUE(load.loaded.has_value()) << load.loaded.error().toString();
    const GuiStepRecord&    last  = reference.steps.back();
    const GuiDesignTabState state = designStateOf(last);
    EXPECT_EQ(load.simulations(), last.simulations);
    EXPECT_EQ(load.display(), std::pair(state.documentBackground, state.documentText));
    // The document's materials of the save, and the user material its launch lug uses, which the
    // load makes a document material (the loading environment's databases do not hold it).
    const std::vector<std::string> materials = load.documentMaterials();
    for (const std::string& material : state.documentMaterials)
    {
        EXPECT_NE(std::ranges::find(materials, material), materials.end()) << material;
    }
    EXPECT_EQ(materials.size(), state.documentMaterials.size() + state.userMaterials.size());
}

TEST(DesignTabReferenceGolden, TheRecordedMaterialsStylesAndColoursAreQtRocketsStoredValues)
{
    // The records the exit test compares QtRocket's state with: QtRocket stores each material,
    // default style and display colour in the text OpenRocket stored.
    const GuiReference reference = designTabReference();
    EXPECT_EQ(materialsQtRocketWritesOtherwise(reference), std::vector<std::string>{});
    EXPECT_EQ(defaultStylesQtRocketStoresOtherwise(reference), std::vector<std::string>{});
    EXPECT_EQ(displayColoursQtRocketStoresOtherwise(reference), std::vector<std::string>{});
}

TEST(DesignTabReferenceGolden, TheLastRecordHoldsWhatTheScenarioStored)
{
    // The nose cone's custom material in the document, the launch lug's in the database (Revert
    // all removed the page's own), the body tube's default style, the 2D background of the design
    // and of new designs (the text colour's change cancelled).
    const GuiReference reference = designTabReference();
    ASSERT_FALSE(reference.steps.empty());
    const GuiDesignTabState state = designStateOf(reference.steps.back());
    EXPECT_EQ(state.documentMaterials,
              std::vector<std::string>{"BULK|Nose cone resin|1150.0|2.0E9|Plastics"});
    EXPECT_EQ(state.userMaterials, std::vector<std::string>{"BULK|Lug plastic|900.0|1.0E9|Custom"});
    using Values = std::map<std::string, std::string, std::less<>>;
    EXPECT_EQ(state.componentColors, (Values{{"BodyTube", "200,30,30"}}));
    EXPECT_EQ(state.componentStyle, (Values{{"BodyTube", "DASHED"}}));
    EXPECT_EQ(state.documentBackground, "230,240,255");
    EXPECT_EQ(state.documentText, std::nullopt);
    EXPECT_EQ(state.applicationBackground, "230,240,255");
    EXPECT_EQ(state.applicationText, std::nullopt);
    EXPECT_TRUE(state.exportDecalsEnabled);
}

// ============================================================================= the tool's fixes

TEST(DesignTabReferenceGolden, TheToolsFixesAreThoseTheListNames)
{
    // The records are OpenRocket's with QtRocket's fixes of bugs 6, 64 and 68 (the tool makes
    // them in OpenRocket's run): kGuiDesignTabToolFixes names every record where one shows. No
    // record shows bug 71's: the design's symmetric components have one diameter.
    const GuiScenario  scenario  = designTabScenario();
    const GuiReference reference = designTabReference();
    EXPECT_EQ(designRecordedToolFixes(reference), listedDesignToolFixes());
    EXPECT_EQ(recordsWithFix(reference, 71), std::vector<std::size_t>{});
    EXPECT_EQ(misplacedScaleUndoFixes(scenario, reference), std::vector<std::string>{});
    EXPECT_EQ(misplacedIgnitionFixesOfTheDesign(scenario, reference), std::vector<std::size_t>{});
}

TEST(DesignTabReferenceGolden, TheFixOfBug64ShowsWhereQtRocketEnablesTheExport)
{
    // OpenRocket's File > Save decal images... keeps the state of the window's creation, disabled
    // for the input without images; the records hold QtRocket's (enabled while the document lists
    // an image), and list the fix exactly where they differ: from the first texture on.
    const GuiReference             reference = designTabReference();
    const std::vector<std::size_t> enabled   = recordsWithTheExportEnabled(reference);
    EXPECT_EQ(recordsWithFix(reference, 64), enabled);
    ASSERT_FALSE(enabled.empty());
    EXPECT_EQ(enabled.front(), 11U);
    EXPECT_EQ(enabled.back() + 1, reference.steps.size());
}

// ================================================================================= the reader

/// A scenario of version 4 whose steps are @p steps (JSON text of the array's elements) after
/// the open step.
[[nodiscard]] std::string scenarioV4(std::string_view steps)
{
    return std::format(R"({{"schema": "gui-scenario", "schemaVersion": 4, "title": "t", "steps": [)"
                       R"({{"step": "open", "file": "tests/data/x.ork"}}{}{}]}})",
                       steps.empty() ? "" : ", ", steps);
}

/// The error of parsing @p text, "" when it parses.
[[nodiscard]] std::string scenarioErrorV4(const std::string& text)
{
    const Result<GuiScenario> parsed = QtRocket::Test::parseGuiScenario(text);
    return parsed ? std::string() : parsed.error().message;
}

/// The step @p at of @p scenario; a test failure and an empty step when it has none.
[[nodiscard]] GuiScenarioStep designStepAt(const Result<GuiScenario>& scenario, std::size_t at)
{
    if (!scenario || at >= scenario->steps.size())
    {
        ADD_FAILURE() << "no step " << at;
        return {};
    }
    return scenario->steps[at];
}

/// The appearance edit of @p step; a test failure and an empty edit when it has none.
[[nodiscard]] GuiAppearanceEdit appearanceOf(const GuiScenarioStep& step)
{
    if (!step.appearance)
    {
        ADD_FAILURE() << "step " << step.index << " has no appearance edit";
        return {};
    }
    return *step.appearance;
}

TEST(GuiScenarioReaderV4, ReadsTheAppearanceEdits)
{
    const Result<GuiScenario> parsed = QtRocket::Test::parseGuiScenario(scenarioV4(
        R"({"step": "edit"},
           {"step": "appearance", "edit": {"field": "colorDefault", "checked": false}},
           {"step": "appearance", "edit": {"field": "figureColorButton", "color": {"rgb": [1, 2, 3], "button": "ok"}}},
           {"step": "appearance", "edit": {"field": "LineStyle", "item": "DASHED"}},
           {"step": "appearance", "edit": {"field": "saveAsDefault", "click": true}},
           {"step": "appearance", "edit": {"field": "textureDropDown", "side": "inside", "item": null}},
           {"step": "appearance", "edit": {"field": "chooseTextureBtn", "side": "outside", "file": {"file": "tests/data/decals/small.png", "button": "open"}}},
           {"step": "appearance", "edit": {"field": "Shine", "side": "outside", "text": "60", "unit": "%"}},
           {"step": "appearance", "edit": {"field": "ScaleX", "side": "outside", "text": "2"}},
           {"step": "appearance", "edit": {"field": "colorButton", "side": "outside", "color": {"button": "cancel"}}},
           {"step": "ok"})"));
    ASSERT_TRUE(parsed.has_value()) << parsed.error().toString();
    EXPECT_EQ(parsed->schemaVersion, 4);
    EXPECT_FALSE(appearanceOf(designStepAt(parsed, 2)).checked);
    EXPECT_EQ(appearanceOf(designStepAt(parsed, 3)).color,
              (QtRocket::Test::GuiColorAnswer{.rgb = std::array{1, 2, 3}, .button = "ok"}));
    EXPECT_EQ(appearanceOf(designStepAt(parsed, 4)).item, "DASHED");
    EXPECT_EQ(appearanceOf(designStepAt(parsed, 5)).field, "saveAsDefault");
    const GuiAppearanceEdit none = appearanceOf(designStepAt(parsed, 6));
    EXPECT_EQ(none.side, "inside");
    EXPECT_FALSE(none.item.has_value());
    EXPECT_EQ(
        appearanceOf(designStepAt(parsed, 7)).file,
        (QtRocket::Test::GuiFileAnswer{.button = "open", .file = "tests/data/decals/small.png"}));
    EXPECT_EQ(appearanceOf(designStepAt(parsed, 8)).text, "60");
    EXPECT_EQ(appearanceOf(designStepAt(parsed, 8)).unit, "%");
    EXPECT_FALSE(appearanceOf(designStepAt(parsed, 9)).unit.has_value());
    EXPECT_EQ(appearanceOf(designStepAt(parsed, 10)).color.button, "cancel");
    // The questions they ask and the files they choose.
    EXPECT_EQ(
        designQuestionKindNames(QtRocket::Test::guiDesignStepQuestions(designStepAt(parsed, 3))),
        std::vector<std::string_view>{"color"});
    EXPECT_EQ(
        designQuestionKindNames(QtRocket::Test::guiDesignStepQuestions(designStepAt(parsed, 7))),
        std::vector<std::string_view>{"openFile"});
    EXPECT_EQ(QtRocket::Test::guiScenarioAnswerFiles(*parsed),
              std::vector<std::string>{"tests/data/decals/small.png"});
}

/// The scale dialog's answer of @p step; a test failure and an empty answer when it has none.
[[nodiscard]] QtRocket::Test::GuiScaleAnswer scaleOfStep(const GuiScenarioStep& step)
{
    if (!step.scale)
    {
        ADD_FAILURE() << "step " << step.index << " answers no scale dialog";
        return {};
    }
    return *step.scale;
}

TEST(GuiScenarioReaderV4, ReadsTheDialogsOfTheDesignTab)
{
    const Result<GuiScenario> parsed = QtRocket::Test::parseGuiScenario(scenarioV4(
        R"({"step": "scale", "answer": {"scope": "subselection", "multiplier": {"text": "150", "unit": "%"}, "scaleMass": false, "scaleOffsets": true, "button": "scale"}},
           {"step": "materials", "answer": {"actions": [
             {"new": {"name": "m", "type": "SURFACE", "density": {"text": "20", "unit": "g/m2"}, "button": "ok"}},
             {"select": {"material": "m", "type": "SURFACE"}},
             {"edit": {"group": "Foams", "button": "cancel"}},
             {"delete": {"message": {"button": "ok"}}},
             {"revertAll": {"button": "no"}}
           ], "button": "ok"}},
           {"step": "viewSettings", "answer": {"edits": [
             {"field": "color2DButton", "color": {"rgb": [0, 0, 0], "button": "ok"}},
             {"field": "reset2DTextButton", "click": true},
             {"field": "saveAsDefault", "confirm": {"button": "yes"}, "message": {"button": "ok"}}
           ], "button": "cancel"}},
           {"step": "exportDecals", "answer": {"decals": ["decals/a.png", "decals/b.png"], "button": "ok", "chooser": {"directory": ".", "button": "open"}, "overwrite": [{"button": "overwrite"}, {"button": "overwriteAll"}]}},
           {"step": "exportDecals", "answer": {"button": "cancel"}},
           {"step": "edit"},
           {"step": "addCustomMaterial", "field": "LineMaterial", "answer": {"name": "x", "addToDatabase": true, "button": "ok"}},
           {"step": "scaleFin", "answer": {"button": "cancel"}},
           {"step": "ok"},
           {"step": "selectSameColor"})"));
    ASSERT_TRUE(parsed.has_value()) << parsed.error().toString();
    const QtRocket::Test::GuiScaleAnswer scale = scaleOfStep(designStepAt(parsed, 1));
    EXPECT_EQ(scale.scope, "subselection");
    EXPECT_EQ(scale.multiplier, (QtRocket::Test::GuiTypedValue{.text = "150", .unit = "%"}));
    EXPECT_EQ(scale.scaleMass, false);
    EXPECT_EQ(scale.scaleOffsets, true);
    const GuiScenarioStep                                 materialsStep = designStepAt(parsed, 2);
    const std::vector<QtRocket::Test::GuiMaterialsAction> actions =
        materialsStep.materials.value_or(QtRocket::Test::GuiMaterialsAnswer{}).actions;
    ASSERT_EQ(actions.size(), 5U);
    EXPECT_EQ(actions[0].custom.type, "SURFACE");
    EXPECT_EQ(actions[1].material, "m");
    EXPECT_EQ(actions[2].custom.group, "Foams");
    EXPECT_TRUE(actions[3].message.has_value());
    EXPECT_EQ(actions[4].revertAll.button, "no");
    EXPECT_EQ(designQuestionKindNames(QtRocket::Test::guiDesignStepQuestions(materialsStep)),
              (std::vector<std::string_view>{"materials", "customMaterial", "customMaterial",
                                             "confirm", "confirm"}));
    const GuiScenarioStep view = designStepAt(parsed, 3);
    EXPECT_EQ(view.viewSettings.value_or(QtRocket::Test::GuiDisplaySettingsAnswer{}).button,
              "cancel");
    EXPECT_EQ(designQuestionKindNames(QtRocket::Test::guiDesignStepQuestions(view)),
              (std::vector<std::string_view>{"displaySettings", "color", "confirm", "confirm"}));
    const GuiScenarioStep exported = designStepAt(parsed, 4);
    EXPECT_EQ(
        exported.exportDecals.value_or(QtRocket::Test::GuiExportDecalsAnswer{}).chooser,
        (QtRocket::Test::GuiSaveChooserAnswer{.button = "open", .file = "", .directory = "."}));
    EXPECT_EQ(designQuestionKindNames(QtRocket::Test::guiDesignStepQuestions(exported)),
              (std::vector<std::string_view>{"exportDecals", "saveFile", "confirm", "confirm"}));
    EXPECT_EQ(
        designQuestionKindNames(QtRocket::Test::guiDesignStepQuestions(designStepAt(parsed, 5))),
        std::vector<std::string_view>{"exportDecals"});
    const GuiScenarioStep custom = designStepAt(parsed, 7);
    EXPECT_EQ(custom.field, "LineMaterial");
    EXPECT_EQ(
        custom.customMaterial.value_or(QtRocket::Test::GuiCustomMaterialAnswer{}).addToDatabase,
        true);
    EXPECT_EQ(scaleOfStep(designStepAt(parsed, 8)).button, "cancel");
}

/// Steps of version 4 that the tool refuses: bugs 60, 66, 78, 82 and 99, a member its widget or
/// dialog does not take, a step in the wrong window, a step of the headless dialogs.
constexpr std::array<std::string_view, 25> kRefusedDesignSteps{
    // The configuration dialog's steps only in Edit's dialog, type only in Save as's.
    R"({"step": "appearance", "edit": {"field": "colorDefault", "checked": true}})",
    R"({"step": "edit"}, {"step": "type", "field": "Length", "text": "1"}, {"step": "ok"})",
    R"({"step": "edit"}, {"step": "editPoint", "row": 0, "column": "X", "text": "1"}, {"step": "ok"})",
    R"({"step": "edit"}, {"step": "scale", "answer": {"button": "cancel"}}, {"step": "ok"})",
    R"({"step": "tab", "tab": "simulations"}, {"step": "selectSameColor"})",
    R"({"step": "edit"})",
    // The appearance edits: a known field, its side, its value member, its items.
    R"({"step": "edit"}, {"step": "appearance", "edit": {"field": "Paint", "checked": true}}, {"step": "ok"})",
    R"({"step": "edit"}, {"step": "appearance", "edit": {"field": "Shine", "text": "1", "unit": "%"}}, {"step": "ok"})",
    R"({"step": "edit"}, {"step": "appearance", "edit": {"field": "LineStyle", "side": "outside", "item": "SOLID"}}, {"step": "ok"})",
    R"({"step": "edit"}, {"step": "appearance", "edit": {"field": "LineStyle", "item": null}}, {"step": "ok"})",
    R"({"step": "edit"}, {"step": "appearance", "edit": {"field": "EdgeMode", "side": "outside", "item": "WRAP"}}, {"step": "ok"})",
    R"({"step": "edit"}, {"step": "appearance", "edit": {"field": "colorButton", "side": "outside", "color": {"rgb": [1, 2, 300], "button": "ok"}}}, {"step": "ok"})",
    R"({"step": "edit"}, {"step": "appearance", "edit": {"field": "materialDefault", "side": "inside", "checked": true}}, {"step": "ok"})",
    R"({"step": "edit"}, {"step": "appearance", "edit": {"field": "saveAsDefault", "click": false}}, {"step": "ok"})",
    // An appearance edit in the dialog of several components (U3, bug 59), also after its OK.
    R"({"step": "select", "paths": [["Sustainer", "Nose Cone"], ["Sustainer", "Body Tube"]]}, {"step": "edit"}, {"step": "appearance", "edit": {"field": "Shine", "side": "outside", "text": "1", "unit": "%"}}, {"step": "ok"})",
    R"({"step": "select", "paths": [["Sustainer", "Nose Cone"], ["Sustainer", "Body Tube"]]}, {"step": "edit"}, {"step": "ok"}, {"step": "edit"}, {"step": "appearance", "edit": {"field": "colorDefault", "checked": false}}, {"step": "ok"})",
    // The dialogs' answers.
    R"({"step": "scale", "answer": {"scope": "all", "button": "scale"}})",
    R"({"step": "scale", "answer": {"button": "ok"}})",
    R"({"step": "edit"}, {"step": "addCustomMaterial", "field": "Material", "answer": {"button": "ok"}}, {"step": "ok"})",
    R"({"step": "edit"}, {"step": "addCustomMaterial", "field": "Wood", "answer": {"name": "w", "button": "ok"}}, {"step": "ok"})",
    R"({"step": "materials", "answer": {"actions": [], "button": "cancel"}})",
    R"({"step": "viewSettings", "answer": {"edits": [{"field": "saveAsDefault", "confirm": {"button": "no"}, "message": {"button": "ok"}}], "button": "ok"}})",
    R"({"step": "exportDecals", "answer": {"decals": ["decals/a.png", "other/a.png"], "button": "ok", "chooser": {"directory": ".", "button": "open"}}})",
    R"({"step": "exportDecals", "answer": {"button": "ok"}})",
    R"({"step": "exportDecals", "answer": {"decals": ["decals/a.png"], "button": "ok", "chooser": {"file": "a/b.png", "button": "save"}}})",
};

/// The steps of @p steps that a scenario of version 4 takes.
[[nodiscard]] std::vector<std::string_view> acceptedDesignSteps(
    std::span<const std::string_view> steps)
{
    std::vector<std::string_view> accepted;
    for (const std::string_view step : steps)
    {
        if (scenarioErrorV4(scenarioV4(step)).empty())
        {
            accepted.push_back(step);
        }
    }
    return accepted;
}

TEST(GuiScenarioReaderV4, RefusesWhatTheToolRefuses)
{
    // The steps of the Design tab in version 3, a schema version the reader does not know (7:
    // version 5 is the design view's 3D view, design_view_3d_reference_golden_tests.cpp, version 6
    // the analysis tools, analysis_tools_reference_golden_tests.cpp; this was version 6 until
    // version 6 became a known version).
    EXPECT_NE(scenarioErrorV4(R"({"schema": "gui-scenario", "schemaVersion": 3, "title": "t",
        "steps": [{"step": "open", "file": "a.ork"}, {"step": "selectSameColor"}]})"),
              "");
    EXPECT_NE(scenarioErrorV4(R"({"schema": "gui-scenario", "schemaVersion": 7, "title": "t",
        "steps": [{"step": "open", "file": "a.ork"}]})"),
              "");
    EXPECT_EQ(acceptedDesignSteps(kRefusedDesignSteps), std::vector<std::string_view>{});
    // Bug 99: a density typed in kg/cm3 (OpenRocket's is 1,000,999 kg/m3).
    EXPECT_NE(
        scenarioErrorV4(scenarioV4(
            std::string(R"({"step": "materials", "answer": {"actions": [{"new": {"name": "m", )") +
            R"("density": {"text": "1", "unit": "kg/cm)" + "\u00b3" +
            R"("}, "button": "ok"}}], "button": "ok"}})")),
        "");
    // An appearance edit in the dialog of one component, also after a selection of several.
    EXPECT_EQ(scenarioErrorV4(scenarioV4(
                  R"({"step": "select", "paths": [["Sustainer", "Nose Cone"], ["Sustainer"]]},
                     {"step": "select", "paths": [["Sustainer", "Body Tube"]]}, {"step": "edit"},
                     {"step": "appearance", "edit": {"field": "Shine", "side": "outside",
                      "text": "1", "unit": "%"}}, {"step": "ok"}, {"step": "edit"},
                     {"step": "appearance", "edit": {"field": "colorDefault", "checked": false}},
                     {"step": "ok"})")),
              "");
    // And what it takes: Save as's design information dialog with a typed field.
    EXPECT_EQ(scenarioErrorV4(scenarioV4(
                  R"({"step": "saveAs"}, {"step": "type", "field": "Designer", "text": "d"},
                     {"step": "ok"}, {"step": "chooseFile", "file": "rocket"})")),
              "");
}

// =================================================================== comparing a GUI's records

/// The record of step @p step of @p reference; a test failure and an empty record when it has
/// none.
[[nodiscard]] GuiStepRecord designRecordAt(const GuiReference& reference, std::size_t step)
{
    if (step >= reference.steps.size())
    {
        ADD_FAILURE() << "the reference has no step " << step;
        return {};
    }
    return reference.steps[step];
}

TEST(GuiRecordComparisonV4, ARecordAgreesWithItself)
{
    std::vector<std::size_t> differing;
    for (const GuiStepRecord& record : designTabReference().steps)
    {
        if (!QtRocket::Test::guiRecordDifferences(record, record).empty())
        {
            differing.push_back(record.index);
        }
    }
    EXPECT_EQ(differing, std::vector<std::size_t>{});
}

// Changes of a record of version 4, each of one member.
[[nodiscard]] GuiStepRecord renameAUserMaterial(GuiStepRecord record)
{
    GuiDesignTabState state = designStateOf(record);
    if (!state.userMaterials.empty())
    {
        state.userMaterials.front() += 'x';
    }
    record.designTab = std::move(state);
    return record;
}
[[nodiscard]] GuiStepRecord storeADefaultStyle(GuiStepRecord record)
{
    GuiDesignTabState state          = designStateOf(record);
    state.componentStyle["NoseCone"] = "DOTTED";
    record.designTab                 = std::move(state);
    return record;
}
[[nodiscard]] GuiStepRecord changeTheDocumentBackground(GuiStepRecord record)
{
    GuiDesignTabState state  = designStateOf(record);
    state.documentBackground = "1,2,3";
    record.designTab         = std::move(state);
    return record;
}
[[nodiscard]] GuiStepRecord disableTheExport(GuiStepRecord record)
{
    GuiDesignTabState state   = designStateOf(record);
    state.exportDecalsEnabled = !state.exportDecalsEnabled;
    record.designTab          = std::move(state);
    return record;
}
[[nodiscard]] GuiStepRecord changeAnExportedFile(GuiStepRecord record)
{
    GuiDesignTabState state = designStateOf(record);
    if (!state.exportedFiles.empty())
    {
        state.exportedFiles.front().size += 1;
    }
    record.designTab = std::move(state);
    return record;
}
[[nodiscard]] GuiStepRecord changeTheSelectedDecals(GuiStepRecord record)
{
    if (!record.questions.empty())
    {
        record.questions.front().decalsAnswered.clear();
    }
    return record;
}
[[nodiscard]] GuiStepRecord changeTheSaveChooser(GuiStepRecord record)
{
    if (record.questions.size() > 1)
    {
        record.questions[1].directory = "elsewhere";
    }
    return record;
}
[[nodiscard]] GuiStepRecord changeTheOverwriteButtons(GuiStepRecord record)
{
    if (record.questions.size() > 2)
    {
        record.questions[2].buttons.pop_back();
    }
    return record;
}
[[nodiscard]] GuiStepRecord forgetTheDesignToolFixes(GuiStepRecord record)
{
    record.toolFixes.clear();
    return record;
}

/// A change of a record.
using DesignRecordChange = GuiStepRecord (*)(GuiStepRecord);

/// The numbers of differences guiRecordDifferences() finds between @p record and its changes by
/// @p changes.
[[nodiscard]] std::vector<std::size_t> designDifferenceCounts(
    const GuiStepRecord& record, std::span<const DesignRecordChange> changes)
{
    std::vector<std::size_t> counts;
    counts.reserve(changes.size());
    for (const DesignRecordChange change : changes)
    {
        counts.push_back(QtRocket::Test::guiRecordDifferences(record, change(record)).size());
    }
    return counts;
}

TEST(GuiRecordComparisonV4, EveryMemberOfTheDesignTabIsCompared)
{
    // Step 53: the export of both images into the directory of the two before, with the
    // selection dialog, the save chooser and OverwritePrompter's question.
    const GuiStepRecord record = designRecordAt(designTabReference(), 53);
    EXPECT_EQ(designQuestionNamesOf(record.questions),
              (std::vector<std::string_view>{"exportDecals", "saveFile", "confirm"}));
    EXPECT_FALSE(designStateOf(record).exportedFiles.empty());
    EXPECT_FALSE(designStateOf(record).userMaterials.empty());
    constexpr std::array<DesignRecordChange, 8> kChanges{
        renameAUserMaterial,  storeADefaultStyle,       changeTheDocumentBackground,
        disableTheExport,     changeAnExportedFile,     changeTheSelectedDecals,
        changeTheSaveChooser, changeTheOverwriteButtons};
    EXPECT_EQ(designDifferenceCounts(record, kChanges),
              std::vector<std::size_t>(kChanges.size(), 1U));
    // The tool's fixes are not compared: they tell where the record came from.
    EXPECT_FALSE(record.toolFixes.empty());
    EXPECT_EQ(QtRocket::Test::guiRecordDifferences(record, forgetTheDesignToolFixes(record)),
              std::vector<std::string>{});
}

/// @p record with the first question's colour, scale, custom material, page or display settings
/// as its answer left them changed.
[[nodiscard]] GuiStepRecord changeTheAnsweredDialog(GuiStepRecord record)
{
    if (record.questions.empty())
    {
        return record;
    }
    GuiQuestion& question = record.questions.front();
    question.colorAnswered.push_back(0);
    question.scaleAnswered.multiplier += '0';
    question.materialAnswered.name += 'x';
    question.pageAnswered.selected     = "x";
    question.displayAnswered.resetText = !question.displayAnswered.resetText;
    return record;
}

/// The steps of @p reference whose first question is of @p kind and whose change by
/// changeTheAnsweredDialog() is not one difference.
[[nodiscard]] std::vector<std::size_t> uncomparedAnswers(const GuiReference& reference,
                                                         GuiQuestionKind     kind)
{
    std::vector<std::size_t> uncompared;
    for (const GuiStepRecord& record : reference.steps)
    {
        if (!record.questions.empty() && record.questions.front().kind == kind &&
            QtRocket::Test::guiRecordDifferences(record, changeTheAnsweredDialog(record)).size() !=
                1U)
        {
            uncompared.push_back(record.index);
        }
    }
    return uncompared;
}

TEST(GuiRecordComparisonV4, EveryDialogOfTheDesignTabIsCompared)
{
    const GuiReference reference = designTabReference();
    for (const GuiQuestionKind kind :
         {GuiQuestionKind::COLOR, GuiQuestionKind::SCALE, GuiQuestionKind::CUSTOM_MATERIAL,
          GuiQuestionKind::MATERIALS, GuiQuestionKind::DISPLAY_SETTINGS})
    {
        EXPECT_EQ(uncomparedAnswers(reference, kind), std::vector<std::size_t>{})
            << QtRocket::Test::guiQuestionName(kind);
    }
}

}  // namespace

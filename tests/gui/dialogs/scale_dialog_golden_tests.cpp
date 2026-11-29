// QtRocket's scale dialog and DesignScaling against OpenRocket's ScaleDialog: the cases of the
// gui-pins family scale-dialog (tests/data/goldens/gui/scale-dialog/scale-dialog.json,
// tests/core/goldens/GoldenScaleDialog.h; tools/openrocket-gui-pins/scale-dialog/cases.txt), each
// OpenRocket's real dialog on a design of the repository, the steps a user takes in it and Scale
// or Cancel. The core's ComponentScalerGolden compares the arithmetic of every case's scale; here
// the GUI's half:
// - the request DesignScaling works out of each case's design (loaded and settled as the probe
//   had it) is OpenRocket's initial state: the scopes offered, the one chosen, whether masses can
//   be scaled, and "Scale from" as QtRocket's fix of OpenRocket bug 71 gives it (the file's
//   fixedInitialSize; OpenRocket's own differs in the cases of kBug71Cases);
// - the dialog of every case, opened with OpenRocket's initial state, is OpenRocket's: its title,
//   modality and default button, its walk (the widgets in order with their texts, states and
//   tooltips), its state after each step and its answer (the choice of Scale, none for Cancel);
// - for a subset of the cases, one or more of every kind (kScaledCases), the whole of a user's
//   scale: DesignScaling's request, the dialog and its steps, Scale, DesignScaling::apply() (or
//   Scale Fin's applyScaleFin()), and then the save compared with OpenRocket's line for line with
//   the core's comparisons and their listed differences (OpenRocket bugs 67, 70 and 72), the
//   fin tabs, the two events of the rocket, the undo step's text (OpenRocket bug 68), nothing at
//   all at 100 % (OpenRocket bug 69), and one undo giving the design back exactly, settled again
//   as the window's painting settles it (OpenRocket's undo does not: the cases' "undone" lines,
//   the default ignition of bug 6; and without the settling, "Dual parachute deployment"'s
//   automatic packed length differs here too, line 107 as in OpenRocket's: the undo state holds
//   the design as it was loaded, before it was settled).

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QPushButton>
#include <QString>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/binding/DoubleBinding.h"
#include "QtRocket/gui/dialogs/ScaleDialog.h"
#include "QtRocket/gui/util/DesignScaling.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/UnitSelector.h"
#include "QtRocket/gui/widgets/UnitSpinBox.h"
#include "QtRocket/gui/widgets/ValueSlider.h"
#include "QtRocket/rocket/AutomaticDimensions.h"
#include "QtRocket/rocket/ComponentChangeEvent.h"
#include "QtRocket/rocket/ComponentScaler.h"
#include "QtRocket/rocket/FinSet.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Uuid.h"
#include "dialogs/simulation/SimulationDialogWalk.h"
#include "goldens/GoldenGuiReference.h"
#include "goldens/GoldenScaleDialog.h"

namespace QtRocket::Gui
{

namespace
{

using ScaleDialogGolden = Gui::Test::GuiTest;
using QtRocket::Test::ScaleDialogCase;
using QtRocket::Test::ScaleDialogState;
using QtRocket::Test::ScaleDialogStep;
using QtRocket::Test::ScaleDialogStepKind;
using ScaleChoice  = UserPrompts::ScaleChoice;
using ScaleRequest = UserPrompts::ScaleRequest;
using ScaleScope   = UserPrompts::ScaleScope;

/// The cases of the file (cases.txt).
constexpr std::size_t kCases = 98;

/// The cases whose "Scale from" OpenRocket's bug 71 makes another than QtRocket's (the diameter of
/// the last symmetric component, or the fallback, where QtRocket takes the largest diameter).
constexpr std::array<std::string_view, 9> kBug71Cases{
    "ex-parallel-boosters-x2",   "ex-pods-airframes-x2",   "ex-pods-powered-x2",
    "ex-parallel-boosters-x0.5", "tr-falcon-9-heavy-x0.5", "tr-multi-stage-event-x2",
    "tr-end-plate-x2",           "tr-alpha-iii-pods-x2",   "tr-alpha-iii-motor-pods-x0.5"};

/// A group of the cases by the prefixes of their ids, compared by a test of its own (so that
/// ctest runs them side by side): the core's groups (component_scaler_golden_tests.cpp).
struct CaseGroup
{
    std::array<std::string_view, 5> prefixes;
    std::size_t                     cases{0};
};

constexpr CaseGroup kExamples{.prefixes = {"ex-"}, .cases = 25};
constexpr CaseGroup kOtherDesigns{.prefixes = {"tr-", "cov-", "gui-", "shoulder-"}, .cases = 24};
constexpr CaseGroup kSelections{.prefixes = {"sel-", "cpl-"}, .cases = 31};
constexpr CaseGroup kParts{.prefixes = {"fin-", "pods-", "boosters-", "mass-", "tube-"},
                           .cases    = 18};

/// The cases scaled through the dialog and DesignScaling, by group: every kind of design (an
/// example, a test rocket, the coverage document, the GUI reference's save, a legacy file), every
/// scope, the steps of each kind, Cancel, 100 %, Scale Fin, pod sets, booster sets, rail buttons,
/// masses and tube fins, and each fixed bug (67: ex-airstart-x2; 70: cov-kitchen-sink-bt-only-x2,
/// mass-dual-chute-x2; 71: ex-parallel-boosters-x0.5, tr-falcon-9-heavy-x0.5; 72:
/// ex-tube-fin-x2, tube-fins-only-x0.5; 69: ex-simple-x1). The others' scales are the core's
/// (ComponentScalerGolden).
constexpr std::array<std::string_view, 5> kScaledExamples{
    "ex-simple-x2", "ex-airstart-x2", "ex-tube-fin-x2", "ex-parallel-boosters-x0.5",
    "ex-simple-x1"};
constexpr std::array<std::string_view, 4> kScaledOtherDesigns{
    "tr-falcon-9-heavy-x0.5", "cov-kitchen-sink-bt-only-x2", "gui-simulations-x2",
    "shoulder-apocd-x2"};
constexpr std::array<std::string_view, 6> kScaledSelections{
    "sel-simple-stage-sub-x2", "sel-simple-inner-bt-x2", "sel-simple-wadding-nomass-x2",
    "sel-simple-nose-to-x2",   "cpl-simple-from-to",     "cpl-simple-cancel"};
constexpr std::array<std::string_view, 6> kScaledParts{
    "fin-three-stage-x1.5",         "fin-pods-cockpit-to", "pods-wing-pods-only-offsets-x2",
    "boosters-set-only-offsets-x2", "mass-dual-chute-x2",  "tube-fins-only-x0.5"};

/// Whether the case @p id belongs to @p group.
[[nodiscard]] bool inGroup(std::string_view id, const CaseGroup& group)
{
    return std::ranges::any_of(group.prefixes, [id](std::string_view prefix) {
        return !prefix.empty() && id.starts_with(prefix);
    });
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

/// The case @p id (a test failure and null when there is none).
[[nodiscard]] const ScaleDialogCase* caseNamed(std::string_view id)
{
    const ScaleDialogCase* found = QtRocket::Test::scaleDialogCase(id);
    if (found == nullptr)
    {
        ADD_FAILURE() << "no case " << id;
    }
    return found;
}

// --------------------------------------------------------------------------- the pinned dialog

/// The dialog's scope of the scaler's @p scope.
[[nodiscard]] ScaleScope dialogScope(ComponentScaler::Scope scope)
{
    switch (scope)
    {
        case ComponentScaler::Scope::ROCKET:
            return ScaleScope::ROCKET;
        case ComponentScaler::Scope::SUBSELECTION:
            return ScaleScope::SUBSELECTION;
        case ComponentScaler::Scope::SELECTION:
            return ScaleScope::SELECTION;
    }
    return ScaleScope::ROCKET;
}

/// The scope of the combo item @p item of the file (a test failure for another text).
[[nodiscard]] ScaleScope pinnedScope(std::string_view item)
{
    const std::optional<ComponentScaler::Scope> scope = QtRocket::Test::scaleScopeOf(item);
    if (!scope.has_value())
    {
        ADD_FAILURE() << "not a scope: " << item;
        return ScaleScope::ROCKET;
    }
    return dialogScope(*scope);
}

/// The request OpenRocket's dialog of @p scaleCase opened with (its first state), "Scale from"
/// @p initialSize.
[[nodiscard]] ScaleRequest pinnedRequest(const ScaleDialogCase& scaleCase, double initialSize)
{
    const ScaleDialogState& opened = scaleCase.states.front();
    ScaleRequest            request;
    for (const std::string& option : opened.options)
    {
        request.scopes.push_back(pinnedScope(option));
    }
    request.initialScope     = pinnedScope(opened.selected);
    request.initialSize      = initialSize;
    request.scaleMassEnabled = opened.scaleMass.enabled;
    return request;
}

/// The choice OpenRocket's Scale made in @p scaleCase (doScale()'s reads of its final state).
[[nodiscard]] ScaleChoice pinnedChoice(const ScaleDialogCase& scaleCase)
{
    const ScaleDialogState& state = scaleCase.finalState();
    return {.scope        = pinnedScope(state.selected),
            .multiplier   = state.multiplier,
            .scaleMass    = state.scaleMass.selected,
            .scaleOffsets = state.scaleOffsets.selected};
}

/// @p state as one line of text, every value as it is (doubles in their shortest form).
[[nodiscard]] std::string stateLine(const ScaleDialogState& state)
{
    std::string options;
    for (const std::string& option : state.options)
    {
        options += (options.empty() ? "" : "|") + option;
    }
    return std::format(
        "options={} selected={} from={} to={} multiplier={} texts=[{}] [{}] [{}] units={} {} {} "
        "slider={} mass={}/{} offsets={}/{}",
        options, state.selected, state.from, state.to, state.multiplier, state.fromText,
        state.toText, state.multiplierText, state.fromUnit, state.toUnit, state.multiplierUnit,
        state.slider, state.scaleMass.enabled, state.scaleMass.selected, state.scaleOffsets.enabled,
        state.scaleOffsets.selected);
}

/// The state of @p dialog as the probe reads OpenRocket's.
[[nodiscard]] ScaleDialogState dialogState(const ScaleDialog& dialog)
{
    ScaleDialogState state;
    const QComboBox& combo = dialog.selectionOption();
    for (int index = 0; index < combo.count(); ++index)
    {
        state.options.push_back(QtStrings::toUtf8(combo.itemText(index)));
    }
    const DoubleBinding& from       = *dialog.fromField();
    const DoubleBinding& to         = *dialog.toField();
    const DoubleBinding& multiplier = *dialog.multiplier();
    state.selected                  = QtStrings::toUtf8(combo.currentText());
    state.from                      = from.value();
    state.to                        = to.value();
    state.multiplier                = multiplier.value();
    state.fromText                  = QtStrings::toUtf8(dialog.fromSpinner().text());
    state.toText                    = QtStrings::toUtf8(dialog.toSpinner().text());
    state.multiplierText            = QtStrings::toUtf8(dialog.multiplierSpinner().text());
    state.fromUnit = QtStrings::toUtf8(QtStrings::unitSymbol(dialog.fromUnit().getSelectedUnit()));
    state.toUnit   = QtStrings::toUtf8(QtStrings::unitSymbol(dialog.toUnit().getSelectedUnit()));
    state.multiplierUnit =
        QtStrings::toUtf8(QtStrings::unitSymbol(dialog.multiplierUnit().getSelectedUnit()));
    state.slider       = dialog.multiplierSlider().value();
    state.scaleMass    = {.enabled  = dialog.scaleMassValues().isEnabled(),
                          .selected = dialog.scaleMassValues().isChecked()};
    state.scaleOffsets = {.enabled  = dialog.scaleOffsets().isEnabled(),
                          .selected = dialog.scaleOffsets().isChecked()};
    return state;
}

/// The check box a step of @p kind clicks.
[[nodiscard]] QCheckBox& boxOf(const ScaleDialog& dialog, ScaleDialogStepKind kind)
{
    return kind == ScaleDialogStepKind::MASS ? dialog.scaleMassValues() : dialog.scaleOffsets();
}

/// The spin box a step of @p kind types into.
[[nodiscard]] const UnitSpinBox& spinBoxOf(const ScaleDialog& dialog, ScaleDialogStepKind kind)
{
    switch (kind)
    {
        case ScaleDialogStepKind::FROM:
            return dialog.fromSpinner();
        case ScaleDialogStepKind::TO:
            return dialog.toSpinner();
        default:
            return dialog.multiplierSpinner();
    }
}

/// Takes @p step in @p dialog as the probe took it in OpenRocket's: what went wrong, or nothing.
[[nodiscard]] std::string takeStep(const ScaleDialog& dialog, const ScaleDialogStep& step)
{
    switch (step.kind)
    {
        case ScaleDialogStepKind::SCOPE:
        {
            // A scope chosen from the combo's items.
            QComboBox& combo = dialog.selectionOption();
            const int  index = combo.findText(QtStrings::fromUtf8(step.value));
            if (index < 0)
            {
                return "the combo box has no item " + step.value;
            }
            combo.setCurrentIndex(index);
            Q_EMIT combo.activated(index);
            return {};
        }
        case ScaleDialogStepKind::MASS:
        case ScaleDialogStepKind::OFFSETS:
        {
            // A click on an enabled box, unless it is as the step wants it.
            QCheckBox& box = boxOf(dialog, step.kind);
            if (box.isChecked() != (step.value == "1"))
            {
                if (!box.isEnabled())
                {
                    return "a click on a disabled box";
                }
                box.click();
            }
            return {};
        }
        case ScaleDialogStepKind::MULTIPLIER:
        case ScaleDialogStepKind::FROM:
        case ScaleDialogStepKind::TO:
            // Text committed into a spinner, as its editor commits it (a commit of the text shown
            // changes nothing: cpl-simple-expression's "from=1+1.5").
            static_cast<void>(Gui::Test::enterText(spinBoxOf(dialog, step.kind), step.value));
            return {};
        case ScaleDialogStepKind::SLIDER:
            dialog.multiplierSlider().setValue(std::stoi(step.value));
            return {};
        case ScaleDialogStepKind::SCALE:
            dialog.scaleButton().click();
            return dialog.result() == QDialog::Accepted ? std::string() : "Scale did not accept";
        case ScaleDialogStepKind::CANCEL:
            dialog.cancelButton().click();
            return dialog.result() == QDialog::Rejected ? std::string() : "Cancel did not reject";
    }
    return "an unknown step";
}

/// What @p dialog showed when it opened and after each step of @p scaleCase but the last, which it
/// takes too; the problems of the steps at the end.
[[nodiscard]] std::vector<std::string> statesThroughTheSteps(const ScaleDialog&     dialog,
                                                             const ScaleDialogCase& scaleCase)
{
    std::vector<std::string> lines{stateLine(dialogState(dialog))};
    for (const ScaleDialogStep& step : scaleCase.steps)
    {
        if (const std::string problem = takeStep(dialog, step); !problem.empty())
        {
            lines.push_back(step.text + ": " + problem);
        }
        if (step.kind != ScaleDialogStepKind::SCALE && step.kind != ScaleDialogStepKind::CANCEL)
        {
            lines.push_back(stateLine(dialogState(dialog)));
        }
    }
    return lines;
}

/// The lines statesThroughTheSteps() has to give for @p scaleCase.
[[nodiscard]] std::vector<std::string> pinnedStates(const ScaleDialogCase& scaleCase)
{
    std::vector<std::string> lines;
    lines.reserve(scaleCase.states.size());
    for (const ScaleDialogState& state : scaleCase.states)
    {
        lines.push_back(stateLine(state));
    }
    return lines;
}

/// Where @p dialog's window options are not those of @p scaleCase (OpenRocket's
/// APPLICATION_MODAL "Scale design" whose default button is Scale).
[[nodiscard]] std::string windowProblems(const ScaleDialog&     dialog,
                                         const ScaleDialogCase& scaleCase)
{
    std::string problems;
    if (QtStrings::toUtf8(dialog.windowTitle()) != scaleCase.title)
    {
        problems += "the title\n";
    }
    if ((scaleCase.modality == "APPLICATION_MODAL") !=
        (dialog.windowModality() == Qt::ApplicationModal))
    {
        problems += "the modality\n";
    }
    const QPushButton& defaultButton =
        dialog.scaleButton().isDefault() ? dialog.scaleButton() : dialog.cancelButton();
    if (!defaultButton.isDefault() ||
        QtStrings::toUtf8(defaultButton.text()) != scaleCase.defaultButton)
    {
        problems += "the default button\n";
    }
    return problems;
}

/// The differences between QtRocket's dialog of @p scaleCase, opened with OpenRocket's initial
/// state, and OpenRocket's, one per line: the window, the walk, each state, the answer.
[[nodiscard]] std::string dialogProblems(const ScaleDialogCase& scaleCase)
{
    const ScaleDialog dialog(pinnedRequest(scaleCase, scaleCase.states.front().from));
    std::string       problems = windowProblems(dialog, scaleCase);
    if (Gui::Test::dialogWalk(dialog) != scaleCase.walk)
    {
        problems += "the walk\n";
        for (const std::string& line : Gui::Test::dialogWalk(dialog))
        {
            problems += "  " + line + "\n";
        }
    }
    const std::vector<std::string> states = statesThroughTheSteps(dialog, scaleCase);
    const std::vector<std::string> pinned = pinnedStates(scaleCase);
    for (std::size_t index = 0; index < std::max(states.size(), pinned.size()); ++index)
    {
        const std::string ours   = index < states.size() ? states[index] : "(none)";
        const std::string theirs = index < pinned.size() ? pinned[index] : "(none)";
        if (ours != theirs)
        {
            problems +=
                std::format("state {}: QtRocket {}\n  OpenRocket {}\n", index, ours, theirs);
        }
    }
    if (scaleCase.scales() && dialog.answer() != pinnedChoice(scaleCase))
    {
        problems += "the answer\n";
    }
    return problems;
}

/// dialogProblems() of every case, each case's under its id.
[[nodiscard]] std::string everyDialogsProblems()
{
    std::string problems;
    for (const ScaleDialogCase& scaleCase : theCases())
    {
        if (const std::string found = dialogProblems(scaleCase); !found.empty())
        {
            problems += scaleCase.id + ":\n" + found;
        }
    }
    return problems;
}

// ----------------------------------------------------------------------------- the requests

/// The ids of @p components, in their order.
[[nodiscard]] std::vector<Uuid> idsOf(std::span<RocketComponent* const> components)
{
    std::vector<Uuid> ids;
    ids.reserve(components.size());
    for (const RocketComponent* const component : components)
    {
        ids.push_back(component->getId());
    }
    return ids;
}

/// The request DesignScaling makes of @p scaleCase over its @p rocket and @p selection: Edit >
/// Scale's, or Scale Fin's for a case of onlySelection (of its one fin set).
[[nodiscard]] ScaleRequest designRequest(const ScaleDialogCase& scaleCase, const Rocket& rocket,
                                         std::span<const Uuid> selection)
{
    if (scaleCase.onlySelection && selection.size() == 1)
    {
        return DesignScaling::scaleFinRequest(rocket, selection.front());
    }
    return DesignScaling::request(rocket, selection, scaleCase.onlySelection);
}

/// A request as text.
[[nodiscard]] std::string requestLine(const ScaleRequest& request)
{
    std::string scopes;
    for (const ScaleScope scope : request.scopes)
    {
        scopes += (scopes.empty() ? "" : "|") + QtStrings::toUtf8(ScaleDialog::scopeText(scope));
    }
    return std::format("{} initial={} size={} mass={}", scopes,
                       QtStrings::toUtf8(ScaleDialog::scopeText(request.initialScope)),
                       request.initialSize, request.scaleMassEnabled);
}

/// The designs of the cases of a group, each loaded once (requests only read them).
class LoadedDesigns
{
public:
    /// The design of @p scaleCase; null after a failure, which is reported.
    [[nodiscard]] QtRocket::Test::LoadedScaleDesign* designOf(const ScaleDialogCase& scaleCase)
    {
        const std::string key = scaleCase.kind + "|" + scaleCase.file;
        if (const auto found = m_designs.find(key); found != m_designs.end())
        {
            return found->second.get();
        }
        Result<QtRocket::Test::LoadedScaleDesign> loaded =
            QtRocket::Test::loadScaleDialogDesign(scaleCase);
        if (!loaded)
        {
            ADD_FAILURE() << scaleCase.id << ": " << loaded.error().toString();
            return nullptr;
        }
        auto design = std::make_unique<QtRocket::Test::LoadedScaleDesign>(std::move(*loaded));
        QtRocket::Test::LoadedScaleDesign* const result = design.get();
        m_designs.emplace(key, std::move(design));
        return result;
    }

private:
    std::map<std::string, std::unique_ptr<QtRocket::Test::LoadedScaleDesign>> m_designs;
};

/// Where DesignScaling's requests of the cases of @p group differ from OpenRocket's initial
/// states (with "Scale from" fixedInitialSize), one line per case; and the cases of the group.
struct RequestComparison
{
    std::size_t cases{0};
    std::size_t bug71{0};
    std::string problems;
};

[[nodiscard]] RequestComparison compareRequests(const CaseGroup& group)
{
    RequestComparison comparison;
    LoadedDesigns     designs;
    for (const ScaleDialogCase& scaleCase : theCases())
    {
        if (!inGroup(scaleCase.id, group))
        {
            continue;
        }
        ++comparison.cases;
        QtRocket::Test::LoadedScaleDesign* const design = designs.designOf(scaleCase);
        if (design == nullptr)
        {
            continue;
        }
        Rocket&                                     rocket = design->loaded.document->getRocket();
        const Result<std::vector<RocketComponent*>> selection =
            QtRocket::Test::scaleDialogSelection(rocket, scaleCase);
        if (!selection)
        {
            comparison.problems += scaleCase.id + ": " + selection.error().toString() + "\n";
            continue;
        }
        const std::string ours = requestLine(designRequest(scaleCase, rocket, idsOf(*selection)));
        const std::string theirs =
            requestLine(pinnedRequest(scaleCase, scaleCase.fixedInitialSize));
        if (ours != theirs)
        {
            comparison.problems +=
                std::format("{}: QtRocket {}\n  OpenRocket {}\n", scaleCase.id, ours, theirs);
        }
        const bool bug71  = scaleCase.fixedInitialSize != scaleCase.states.front().from;
        const bool listed = std::ranges::find(kBug71Cases, scaleCase.id) != kBug71Cases.end();
        if (bug71)
        {
            ++comparison.bug71;
        }
        if (bug71 != listed)
        {
            comparison.problems +=
                scaleCase.id + ": bug 71 " + (bug71 ? "unlisted" : "listed") + "\n";
        }
    }
    return comparison;
}

/// The cases of kBug71Cases in @p group.
[[nodiscard]] std::size_t listedBug71Cases(const CaseGroup& group)
{
    std::size_t count = 0;
    for (const std::string_view id : kBug71Cases)
    {
        if (inGroup(id, group))
        {
            ++count;
        }
    }
    return count;
}

/// Expects DesignScaling's requests of the cases of @p group to be OpenRocket's initial states
/// with fix 71's "Scale from".
void expectTheRequestsOf(const CaseGroup& group)
{
    const RequestComparison comparison = compareRequests(group);
    EXPECT_EQ(comparison.problems, "");
    EXPECT_EQ(comparison.cases, group.cases);
    EXPECT_EQ(comparison.bug71, listedBug71Cases(group));
}

// -------------------------------------------------------------------------------- the scales

/// The change events of a rocket while this lives: whether each was AEROMASS_CHANGE of the rocket.
class RocketEvents
{
public:
    explicit RocketEvents(Rocket& rocket)
      : m_connection(
            rocket.addComponentChangeListener([this, &rocket](const ComponentChangeEvent& event) {
                m_events.push_back(event.getType() == ComponentChangeEvent::kAeromassChange &&
                                   event.getSource() == &rocket);
            }))
    {
    }

    /// One entry per event: whether it was the rocket's AEROMASS_CHANGE.
    [[nodiscard]] const std::vector<bool>& events() const noexcept { return m_events; }

private:
    std::vector<bool>                       m_events;
    ComponentChangeSignal::ScopedConnection m_connection;
};

/// A design of a case as the probe had it before the dialog.
struct DesignBefore
{
    QtRocket::Test::LoadedScaleDesign              design;
    std::vector<RocketComponent*>                  selection;
    std::string                                    save;
    std::vector<QtRocket::Test::ScaleDialogFinTab> fins;
};

[[nodiscard]] std::optional<DesignBefore> designBefore(const ScaleDialogCase& scaleCase)
{
    Result<QtRocket::Test::LoadedScaleDesign> design =
        QtRocket::Test::loadScaleDialogDesign(scaleCase);
    if (!design)
    {
        ADD_FAILURE() << scaleCase.id << ": " << design.error().toString();
        return std::nullopt;
    }
    // OpenFileWorker: a design opened from a file is saved.
    design->loaded.document->setSaved(true);
    Rocket&                               rocket = design->loaded.document->getRocket();
    Result<std::vector<RocketComponent*>> selection =
        QtRocket::Test::scaleDialogSelection(rocket, scaleCase);
    const Result<std::string> save = QtRocket::Test::scaleDialogSave(
        *design->loaded.document, design->environment->preferences());
    if (!selection || !save)
    {
        ADD_FAILURE() << scaleCase.id << ": "
                      << (!selection ? selection.error() : save.error()).toString();
        return std::nullopt;
    }
    std::vector<QtRocket::Test::ScaleDialogFinTab> fins =
        QtRocket::Test::scaleDialogFinTabs(rocket);
    return DesignBefore{.design    = std::move(*design),
                        .selection = std::move(*selection),
                        .save      = *save,
                        .fins      = std::move(fins)};
}

/// The paths of the fin sets a scale of @p choice covers (none for a multiplier of 1).
[[nodiscard]] std::vector<QtRocket::Test::GuiComponentPath> scaledFinSets(
    Rocket& rocket, const ScaleChoice& choice, std::span<RocketComponent* const> selection)
{
    std::vector<QtRocket::Test::GuiComponentPath> paths;
    if (ComponentScaler::isIdentity(choice.multiplier))
    {
        return paths;
    }
    for (const RocketComponent* const component :
         ComponentScaler::components(rocket, DesignScaling::scalerScope(choice.scope), selection))
    {
        if (dynamic_cast<const FinSet*>(component) != nullptr)
        {
            paths.push_back(QtRocket::Test::guiComponentPathOf(*component));
        }
    }
    return paths;
}

/// The lines of kScaleSaveDifferences of the case @p id.
[[nodiscard]] std::size_t listedDifferences(std::string_view id)
{
    std::size_t count = 0;
    for (const QtRocket::Test::ScaleSaveDifference& difference :
         QtRocket::Test::kScaleSaveDifferences)
    {
        if (difference.caseId == id)
        {
            ++count;
        }
    }
    return count;
}

/// DesignScaling's scale of @p choice: Edit > Scale's, or Scale Fin's of a case of onlySelection.
bool applyChoice(const ScaleDialogCase& scaleCase, OpenRocketDocument& document,
                 std::span<const Uuid> selection, const ScaleChoice& choice)
{
    if (scaleCase.onlySelection && !selection.empty())
    {
        return DesignScaling::applyScaleFin(document, selection.front(), selection.subspan(1),
                                            choice);
    }
    return DesignScaling::apply(document, selection, choice);
}

/// The save of @p document, or an empty text after a failure that is reported.
[[nodiscard]] std::string saveOf(const ScaleDialogCase& scaleCase, OpenRocketDocument& document,
                                 const DesignBefore& before)
{
    const Result<std::string> save =
        QtRocket::Test::scaleDialogSave(document, before.design.environment->preferences());
    if (!save)
    {
        ADD_FAILURE() << scaleCase.id << ": " << save.error().toString();
        return {};
    }
    return *save;
}

/// What the document's undo of the scale gives back that differs from the save before (the
/// design settled again, as the window's painting settles it: see the file comment).
[[nodiscard]] std::string undoProblems(const ScaleDialogCase& scaleCase,
                                       OpenRocketDocument& document, const DesignBefore& before)
{
    document.undo();
    if (const Result<int> settled = settleAutomaticDimensions(document.getRocket()); !settled)
    {
        return "settling after the undo: " + settled.error().toString() + "\n";
    }
    const std::string undone = saveOf(scaleCase, document, before);
    if (undone == before.save)
    {
        return {};
    }
    std::string problems = "the undo does not give the design back:\n";
    const Result<std::vector<QtRocket::Test::ScaleDialogLineChange>> changes =
        QtRocket::Test::scaleDialogChanges(before.save, undone);
    for (const QtRocket::Test::ScaleDialogLineChange& change :
         changes ? *changes : std::vector<QtRocket::Test::ScaleDialogLineChange>())
    {
        problems += std::format("  {} {} {}\n", change.sign, change.line, change.text);
    }
    return problems;
}

/// What a scale through DesignScaling did that a scale of OpenRocket's did not, after the
/// dialog's answer @p choice; @p applied whether DesignScaling scaled.
[[nodiscard]] std::string documentProblems(const ScaleDialogCase&    scaleCase,
                                           const OpenRocketDocument& document, bool applied,
                                           const ScaleChoice& choice, const RocketEvents& events)
{
    std::string problems;
    if (ComponentScaler::isIdentity(choice.multiplier))
    {
        // OpenRocket bug 69: nothing at all (OpenRocket's two events and an undo step).
        if (applied || !events.events().empty() || !document.isSaved() ||
            document.isUndoAvailable())
        {
            problems += "a scale by 100 % did something (bug 69)\n";
        }
        return problems;
    }
    if (!applied || events.events() != std::vector<bool>(scaleCase.events.size(), true) ||
        scaleCase.events.size() != 2)
    {
        problems += "not OpenRocket's two AEROMASS_CHANGE events of the rocket\n";
    }
    // OpenRocket bug 68: the step is the scale's (OpenRocket's has no text).
    if (document.getUndoDescription() !=
        std::optional<std::string>(QtStrings::toUtf8(DesignScaling::undoDescription(choice.scope))))
    {
        problems += "the undo text (bug 68)\n";
    }
    if (document.isSaved() != scaleCase.undoAfter.saved ||
        document.isUndoAvailable() != scaleCase.undoAfter.undoAvailable)
    {
        problems += "the saved state or the undo\n";
    }
    return problems;
}

/// Scales the design of @p scaleCase through the dialog and DesignScaling as a user does, and
/// compares the outcome with OpenRocket's: the problems, one per line.
[[nodiscard]] std::string scaleProblems(const ScaleDialogCase& scaleCase)
{
    std::optional<DesignBefore> before = designBefore(scaleCase);
    if (!before.has_value())
    {
        return "no design\n";
    }
    OpenRocketDocument&     document  = *before->design.loaded.document;
    Rocket&                 rocket    = document.getRocket();
    const std::vector<Uuid> selection = idsOf(before->selection);
    if (document.isSaved() != scaleCase.undoBefore.saved ||
        document.isUndoAvailable() != scaleCase.undoBefore.undoAvailable)
    {
        return "not OpenRocket's design before the dialog: saved or undo\n";
    }

    const ScaleDialog dialog(designRequest(scaleCase, rocket, selection));
    for (const ScaleDialogStep& step : scaleCase.steps)
    {
        if (const std::string problem = takeStep(dialog, step); !problem.empty())
        {
            return step.text + ": " + problem + "\n";
        }
    }
    if (!scaleCase.scales())
    {
        // Cancel: the dialog answers nothing, and nothing is scaled.
        return saveOf(scaleCase, document, *before) == before->save && document.isSaved()
                   ? std::string()
                   : "Cancel changed the design\n";
    }
    const ScaleChoice choice = dialog.answer();
    if (choice != pinnedChoice(scaleCase))
    {
        return "not OpenRocket's choice\n";
    }
    const std::vector<QtRocket::Test::GuiComponentPath> scaled =
        scaledFinSets(rocket, choice, before->selection);
    const RocketEvents events(rocket);
    const bool         applied  = applyChoice(scaleCase, document, selection, choice);
    std::string        problems = documentProblems(scaleCase, document, applied, choice, events);

    QtRocket::Test::ScaleComparison comparison = QtRocket::Test::compareScaledSave(
        scaleCase, before->save, saveOf(scaleCase, document, *before));
    QtRocket::Test::compareScaledFinTabs(
        scaleCase, before->fins, QtRocket::Test::scaleDialogFinTabs(rocket), scaled, comparison);
    problems += comparison.report;
    if (comparison.lines != scaleCase.changes.size() ||
        comparison.expected != listedDifferences(scaleCase.id))
    {
        problems += std::format("compared {} of {} lines, {} of {} listed differences\n",
                                comparison.lines, scaleCase.changes.size(), comparison.expected,
                                listedDifferences(scaleCase.id));
    }
    if (applied)
    {
        problems += undoProblems(scaleCase, document, *before);
    }
    return problems;
}

/// Expects the scales of @p ids through the dialog and DesignScaling to be OpenRocket's.
void expectTheScalesOf(std::span<const std::string_view> ids)
{
    std::string problems;
    for (const std::string_view id : ids)
    {
        if (const ScaleDialogCase* const scaleCase = caseNamed(id); scaleCase != nullptr)
        {
            if (const std::string found = scaleProblems(*scaleCase); !found.empty())
            {
                problems += std::string(id) + ":\n" + found;
            }
        }
    }
    EXPECT_EQ(problems, "");
}

TEST_F(ScaleDialogGolden, TheFileHoldsEveryCase)
{
    EXPECT_EQ(theCases().size(), kCases);
}

TEST_F(ScaleDialogGolden, EveryCasesDialogIsOpenRocketsScaleDesign)
{
    EXPECT_EQ(everyDialogsProblems(), "");
}

TEST_F(ScaleDialogGolden, TheRequestsOfTheExamplesAreOpenRocketsWithFix71)
{
    expectTheRequestsOf(kExamples);
}

TEST_F(ScaleDialogGolden, TheRequestsOfTheTestRocketsAndOtherDesignsAreOpenRocketsWithFix71)
{
    expectTheRequestsOf(kOtherDesigns);
}

TEST_F(ScaleDialogGolden, TheRequestsOfTheSelectionsAreOpenRockets)
{
    expectTheRequestsOf(kSelections);
}

TEST_F(ScaleDialogGolden, TheRequestsOfScaleFinPodsMassesAndTubeFinsAreOpenRockets)
{
    expectTheRequestsOf(kParts);
}

TEST_F(ScaleDialogGolden, ScalesExamplesAsOpenRocketsDialog)
{
    expectTheScalesOf(kScaledExamples);
}

TEST_F(ScaleDialogGolden, ScalesTestRocketsAndOtherDesignsAsOpenRocketsDialog)
{
    expectTheScalesOf(kScaledOtherDesigns);
}

TEST_F(ScaleDialogGolden, ScalesSelectionsThroughTheStepsAsOpenRocketsDialog)
{
    expectTheScalesOf(kScaledSelections);
}

TEST_F(ScaleDialogGolden, ScalesFinsPodsMassesAndTubeFinsAsOpenRocketsDialog)
{
    expectTheScalesOf(kScaledParts);
}

}  // namespace

}  // namespace QtRocket::Gui

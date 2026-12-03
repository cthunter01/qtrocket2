#pragma once

#include <span>
#include <vector>

#include <QCoreApplication>
#include <QString>

#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/rocket/ComponentScaler.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket
{
class OpenRocketDocument;
class Rocket;
class RocketComponent;
}  // namespace QtRocket

namespace QtRocket::Gui
{

/// What OpenRocket's scale dialog works out and does around its fields (swing
/// gui/dialogs/ScaleDialog.java, init(): the options at 273-293, the initial size at 301-328, the
/// initial option at 382-394 and the mass box at 458-469; the Scale button's action at 479-494 and
/// doScale() at 514-568), without the dialog: the request it opens with, before
/// UserPrompts::askScale() (dialogs/ScaleDialog), and the scale of the choice made with its Scale
/// button, after the dialog has closed. Its callers are Edit > Scale, the tree's and the figure's
/// popup and the configuration dialog's kebab menu, which all trigger the window's Scale action
/// (main/RocketActions' ScaleAction; main/ConfigDialogRequests hands it to the kebab), and the fin
/// point editor's Scale Fin (configdialog/FreeformFinSetConfig): this is util, which both reach.
///
/// The selection is a list of component ids (DocumentSelectionModel::selectedComponentIds(),
/// FinPointSelection's ids), looked up in the rocket at each use: the scale's question is modal,
/// and an id whose component went meanwhile (an undo in another window, a timer's change) is left
/// out, so that no component pointer outlives the question. The calls go:
///
///     const std::vector<Uuid> ids = selection.selectedComponentIds();
///     const UserPrompts::ScaleRequest request = DesignScaling::request(rocket, ids);
///     const std::optional<UserPrompts::ScaleChoice> choice = prompts.askScale(window, request);
///     if (<the window, and so the document, still there> && choice.has_value())
///         DesignScaling::apply(document, ids, *choice);
///
/// request() (ScaleDialog.init()):
/// - the scopes of "Scale:" (scopes()): "Entire rocket" unless only the selection may be scaled
///   (Scale Fin's onlySelection), "Selection and all subcomponents" when a selected component has
///   children, "Only selected component(s)" when something is selected;
/// - the scope chosen when it opens (initialScope()): the second when there are several, the
///   selection is not empty and holds neither the rocket nor an axial stage that is no parallel
///   stage (Java's "entireRocket" flag), else the first;
/// - "Scale from" and "to" (initialSize()): for one selected component a symmetric component's
///   diameter (the larger of twice its fore and twice its aft radius), a booster set's or pod
///   set's radius offset, any other component's length (a fin set's root chord); for none or
///   several the largest diameter of the rocket's symmetric components (OpenRocket bug 71, see
///   below); below kSmallestInitialSize, kDefaultInitialSize rounded in the default length unit;
/// - whether "Update explicit mass values" is enabled (isMassScalable()): a component of the
///   rocket, the rocket included, is a mass component or has its mass overridden.
///
/// apply() (the Scale button's action and doScale()): nothing at all when the multiplier is 1
/// (ComponentScaler::isIdentity(), OpenRocket bug 69); nothing either when the choice is not
/// "Entire rocket" and none of the selection is left. Otherwise:
/// 1. OpenRocketDocument::startUndo() with the scope's undo text (undoDescription(): "Scale
///    rocket", "Scale components", "Scale component");
/// 2. Rocket::enableEvents(false), the scale (ComponentScaler::scaleDesign() of the choice), then
///    Rocket::enableEvents(true), which fires AEROMASS_CHANGE, and the dialog's own
///    AEROMASS_CHANGE of the rocket: Java's two events;
/// 3. OpenRocketDocument::stopUndo().
/// A throw on the way still turns the events back on and ends the undo item (Java's finally
/// around the scale ends the undo item only).
///
/// Scale Fin (FreeformFinSetConfig.java:321-328): scaleFinRequest() is the request of the main
/// fin set alone with onlySelection (only "Only selected component(s)", whose offsets start
/// unticked; "Scale from" its root chord), and applyScaleFin() scales every fin set of the fin
/// point editor's selection, each by its own values (O-M5-7; Java's config listeners would copy
/// the main fin set's scaled values to the others). The caller brackets it in the editor's
/// beginFinPointEdit() and commitFinPointEdit(), as Java does.
///
/// Deviations from OpenRocket:
/// - OpenRocket bug 68: Java's doScale() starts its undo item after the Scale button has turned
///   the rocket's events off, so the scale changes nothing the document hears of before its
///   stopUndo(), which then finds the document clean; the events that follow label the undo step
///   with whatever came before ("Undo" without a name, or the action before the scale: "Undo
///   (Modify Body Tube)"). Here startUndo() comes before the events go off and stopUndo() after
///   both events: the step is "Scale rocket", "Scale components" or "Scale component".
/// - OpenRocket bug 69: a scale by 100 % fires Java's two events and leaves an undo step, so the
///   design is marked modified although nothing changed. Here it does nothing.
/// - OpenRocket bug 71: for no or several selected components, Java's "Scale from" is the
///   diameter of the last symmetric component in tree order (a pod's, a booster's, a fin can's:
///   "Pods--airframes and winglets" shows 10 cm, its fallback, where its body is 3.37 cm). Here it
///   is the largest diameter, as Java's comment says ("the maximum body diameter").
/// - Scale Fin with several freeform fin sets scales each by its own values (O-M5-7, U-M5-7).
/// - The dialog answers its choice and the scale happens after it has closed, to the selection
///   kept as ids (UserPrompts::askScale()); Java scales in the button's action before it hides
///   the dialog, on the components it was given.
class DesignScaling
{
    Q_DECLARE_TR_FUNCTIONS(DesignScaling)

public:
    /// "Scale from" when the selection gives nothing usable (ScaleDialog.DEFAULT_INITIAL_SIZE), in
    /// m, before it is rounded in the default length unit.
    static constexpr double kDefaultInitialSize = 0.1;
    /// Below this size, in m, the selection's size is not used (init(): initialSize < 0.001).
    static constexpr double kSmallestInitialSize = 0.001;

    DesignScaling() = delete;

    /// The request of the scale dialog over @p rocket with the components @p selection names
    /// selected, in their order (see the class comment); an id that is not in @p rocket is left
    /// out. With @p onlySelection the dialog offers no "Entire rocket" (Java's
    /// ScaleDialog(..., true): Scale Fin).
    /// @throws BugError with @p onlySelection when none of @p selection is in @p rocket (the
    ///         dialog would offer no scope)
    [[nodiscard]] static UserPrompts::ScaleRequest request(const Rocket&         rocket,
                                                           std::span<const Uuid> selection,
                                                           bool onlySelection = false);

    /// The request of Scale Fin: request() of @p finSet alone with onlySelection.
    /// @throws BugError when @p finSet is not in @p rocket
    [[nodiscard]] static UserPrompts::ScaleRequest scaleFinRequest(const Rocket& rocket,
                                                                   const Uuid&   finSet);

    /// The items of "Scale:" for @p selection (the components themselves, in their order).
    [[nodiscard]] static std::vector<UserPrompts::ScaleScope> scopes(
        std::span<const RocketComponent* const> selection, bool onlySelection);

    /// The item of @p scopes chosen when the dialog opens over @p selection.
    /// @throws BugError when @p scopes is empty
    [[nodiscard]] static UserPrompts::ScaleScope initialScope(
        std::span<const UserPrompts::ScaleScope> scopes,
        std::span<const RocketComponent* const>  selection);

    /// "Scale from" and "to" when the dialog opens over @p rocket with @p selection selected, in m
    /// (OpenRocket bug 71 fixed: see the class comment).
    [[nodiscard]] static double initialSize(const Rocket&                           rocket,
                                            std::span<const RocketComponent* const> selection);

    /// Whether "Update explicit mass values" is enabled: a component of @p rocket (the rocket
    /// included) is a mass component or has its mass overridden.
    [[nodiscard]] static bool isMassScalable(const Rocket& rocket);

    /// The undo text of a scale of @p scope (ScaleDialog.undo.scaleRocket, scaleComponents,
    /// scaleComponent).
    [[nodiscard]] static QString undoDescription(UserPrompts::ScaleScope scope);

    /// The scaler's scope of the dialog's @p scope.
    [[nodiscard]] static ComponentScaler::Scope scalerScope(UserPrompts::ScaleScope scope);

    /// Scales @p document's design as @p choice says, in one undo step (see the class comment):
    /// whether anything was scaled. @p selection names the components selected when the dialog
    /// opened, in their order; those no longer in the rocket are left out.
    /// @throws BugError when the multiplier is outside UserPrompts::ScaleChoice's range (or a NaN):
    ///         the dialog cannot answer one
    static bool apply(OpenRocketDocument& document, std::span<const Uuid> selection,
                      const UserPrompts::ScaleChoice& choice);

    /// Scale Fin's scale: apply() of @p choice to the main fin set @p mainFinSet and the other fin
    /// sets @p otherFinSets of the fin point editor (FinPointSelection's mainId() and
    /// otherIds()), each scaled by its own values: whether anything was scaled.
    /// @throws BugError when the choice is not "Only selected component(s)" (the only scope of
    ///         scaleFinRequest()), and as apply()
    static bool applyScaleFin(OpenRocketDocument& document, const Uuid& mainFinSet,
                              std::span<const Uuid>           otherFinSets,
                              const UserPrompts::ScaleChoice& choice);
};

}  // namespace QtRocket::Gui

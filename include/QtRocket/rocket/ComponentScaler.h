#pragma once

#include <span>
#include <vector>

namespace QtRocket
{

class Rocket;
class RocketComponent;

/// Scales the parts of a design: the scalers of OpenRocket's scale dialog (swing
/// gui/dialogs/ScaleDialog.java: the tables SCALERS_NO_OFFSET and SCALERS_OFFSET at 85-210,
/// doScale(), scale(), scaleOffset(), addChildrenToSelection() and the Scaler classes at
/// 514-912), without the dialog. The dialog, its undo item and its events are the GUI's
/// (Milestone 5: util/DesignScaling and dialogs/ScaleDialog).
///
/// What a scale changes, by component class, every value multiplied as it is stored (an offset
/// in its own method, a relative radius offset as the relative number):
/// - the offsets (scaleOffset(), only when the dialog's "Scale component offsets" is ticked):
///   every component's axial offset; a booster set's and a pod set's radius offset; a rail
///   button's instance separation; a mass object's and a ring component's radial position;
/// - the dimensions (scale()), per class with the superclass first, as Java walks the class chain
///   from RocketComponent down:
///   - every component: its overrides (see "Deviations", bug 70): the CG override x times the
///     multiplier while the CG is overridden; with scaleMass, the override mass times the cube
///     of the multiplier while the mass is overridden;
///   - a SymmetricComponent: the length (Java's BodyComponent), then the wall thickness unless it
///     is filled;
///   - a Transition that is not a nose cone: its fore and aft radii (each unless automatic) and
///     its fore and aft shoulder radii (without clamping): a multiplier of at least 1 the radii
///     first, a smaller one the shoulders first, as a radius setter clamps the shoulder radius
///     to the new radius; then the fore shoulder's thickness and length and the aft shoulder's;
///   - a NoseCone (Transition's scalers are skipped for it): the base radius (unless automatic)
///     and the shoulder radius (clamped to the base radius), in the order of the transition's;
///     then the shoulder's thickness and length (all through the base accessors, so a flipped
///     nose cone too);
///   - a BodyTube: the outer radius unless automatic, the motor overhang;
///   - a RailButton: a multiplier of at least 1 the outer diameter, inner diameter, total
///     height, base height and flange height in this order, a smaller one the inner diameter,
///     outer diameter, base height, flange height and total height (the screw height is not
///     scaled);
///   - a LaunchLug: the outer radius, the thickness and the length;
///   - a FinSet: the thickness and the tab's height (limited by the parent, as setTabHeight()
///     does), length and position (the tab offset method ABSOLUTE while the fin is scaled, then
///     restored, and a trapezoidal fin's tab offset scaled in its method; see bug 67); then a
///     TrapezoidFinSet's sweep, root chord, tip chord and height, an EllipticalFinSet's length and
///     height, a FreeformFinSet's points (every coordinate and the weight,
///     FreeformFinSet::setPoints() without the tab validation). The fillet radius, the cant and the
///     radius offset are not scaled;
///   - a TubeFinSet (see bug 72): the length, then the outer radius (unless automatic) and the
///     wall thickness, in the order of a thickness ring's;
///   - a MassObject: the radius unless automatic, the length; then a MassComponent's mass times
///     the cube of the multiplier (with scaleMass), a Parachute's diameter and line length, a
///     Streamer's strip length and width, a ShockCord's cord length;
///   - a RingComponent: the length; then a ThicknessRingComponent's outer radius (unless
///     automatic) and thickness (a multiplier of at least 1 the radius first, a smaller one the
///     thickness first), an InnerTube's motor overhang besides; a RadiusRingComponent's outer and
///     inner radii (each unless automatic; a multiplier of at least 1 the outer first, a smaller
///     one the inner first).
///   The Rocket, the stages and the pod sets have no dimensions of their own. Java's Sleeve (a
///   RingComponent whose inner radius and thickness are not scaled, as ScaleSleeveTest pins) has
///   no counterpart: QtRocket has no Sleeve (ComponentKind.h).
///
/// A dimension that is automatic is skipped without its getter being called (the getters of
/// automatic dimensions store what they compute). Other automatic values are read as they are
/// computed and set, which makes them manual, as in Java: a parachute's automatic line length
/// (1.5 times the diameter just scaled) and a shock cord's automatic cord length (from the
/// rocket's length at that moment). Every value is its stored value times the multiplier (a
/// mass times MathUtil::pow3() of it), and a tab's position is converted between the offset
/// methods with + and -, so the results are the same on every platform. A setter that
/// changes a preset value clears the preset, as in Java (a scaled component loses its preset).
/// The setters fire their events: the dialog disables the rocket's events around scaleAll()
/// and fires AEROMASS_CHANGE afterwards (the GUI's DesignScaling).
///
/// Deviations from OpenRocket, each an OpenRocket bug the user decided to fix (plan 12.4):
/// - Bug 67: Java's FinSetScaler restores the tab's offset method before a TrapezoidFinSet's
///   root chord is scaled, and TrapezoidFinSet::setRootChord() then recomputes the tab position
///   from the offset kept for the old root chord: a tab positioned from the MIDDLE moves back by
///   (multiplier - 1) * root chord / 2 (from the BOTTOM by twice that), off the fin. Here the
///   method is restored after the fin's shape is scaled, so the tab stays where it is scaled to,
///   and a trapezoidal fin's tab is then given its offset (in its method) times the multiplier:
///   the same place, and an offset of 0 stays exactly 0. The offset of an elliptical or freeform
///   fin's tab is the one Java gives it (worked out from the scaled position: that of the new
///   length).
/// - Bug 70: Java's OverrideScaler sits among the offset scalers (SCALERS_OFFSET), so "Update
///   explicit mass values" scaled no override mass (and no CG override) unless "Scale component
///   offsets" was ticked too. Here the overrides are dimensions: scale() scales them, whatever
///   the offsets (the CG override is in the component's own frame). scaleOffset() scales the
///   offsets alone, and has no scaleMass, which only the overrides read.
/// - Bug 72: Java has no scaler for a TubeFinSet: a scale left the tube fins at their length,
///   radius and wall thickness. Here they are scaled as listed above.
class ComponentScaler
{
public:
    /// What a scale covers: the options of the dialog's "Scale:" combo.
    enum class Scope
    {
        /// "Entire rocket": the Rocket and every component, in tree order.
        ROCKET,
        /// "Selection and all subcomponents": the selection, then the subcomponents of each
        /// selected component.
        SUBSELECTION,
        /// "Only selected component(s)": the selection.
        SELECTION,
    };

    /// The smallest multiplier (Java's SCALE_MIN): 1 %.
    static constexpr double kScaleMin = 0.01;
    /// The largest multiplier (Java's SCALE_MAX): 10000 %.
    static constexpr double kScaleMax = 100.0;

    ComponentScaler() = delete;

    /// Whether @p multiplier is 1 within MathUtil::equals(): a scale by it changes nothing, and
    /// Java's doScale() returns before it opens its undo item ("Scaling by value 1.0 - nothing
    /// to do"). scaleAll() and scaleDesign() then do nothing.
    [[nodiscard]] static bool isIdentity(double multiplier) noexcept;

    /// The components a scale of @p scope covers, collected before anything is scaled, in the
    /// order they are scaled (Java's doScale()):
    /// - ROCKET: @p rocket itself, then every component in pre-order (Java's
    ///   document.getRocket(), iterated with the rocket included); the selection is not read;
    /// - SUBSELECTION: @p selection in its order, then for each selected component its
    ///   subcomponents in pre-order, each one not yet present appended (Java's
    ///   addChildrenToSelection());
    /// - SELECTION: @p selection as it is.
    /// @throws BugError when a selected component is null or not in @p rocket's tree.
    [[nodiscard]] static std::vector<RocketComponent*> components(
        Rocket& rocket, Scope scope, std::span<RocketComponent* const> selection);

    /// Scales @p components by @p multiplier as the dialog's Scale button does (doScale()
    /// without its undo item): nothing when isIdentity(); otherwise, with @p scaleOffsets, the
    /// offsets of every component first (scaleOffset()), then the dimensions of every component
    /// (scale(), with @p scaleMass: "Update explicit mass values").
    /// @throws BugError when @p multiplier is outside kScaleMin ... kScaleMax (or a NaN): the
    ///         dialog's spinner cannot give one (Java: handleErrorCondition("Illegal multiplier
    ///         value")).
    static void scaleAll(std::span<RocketComponent* const> components, double multiplier,
                         bool scaleMass, bool scaleOffsets);

    /// scaleAll() of components(@p rocket, @p scope, @p selection): the whole of the dialog's
    /// doScale() without its undo item. Nothing is collected when isIdentity().
    /// @throws BugError as components() and scaleAll().
    static void scaleDesign(Rocket& rocket, Scope scope,
                            std::span<RocketComponent* const> selection, double multiplier,
                            bool scaleMass, bool scaleOffsets);

    /// Scales the dimensions of @p component alone by @p multiplier (Java's scale(): the
    /// SCALERS_NO_OFFSET of its class chain, and the overrides since bug 70; see the class
    /// comment). @p scaleMass scales a mass component's mass and an override mass by the cube of
    /// the multiplier. Any multiplier is taken, 1 included (every value is then set again).
    static void scale(RocketComponent& component, double multiplier, bool scaleMass);

    /// Scales the offsets of @p component alone by @p multiplier (Java's scaleOffset(): the
    /// SCALERS_OFFSET of its class chain, without the overrides since bug 70). Any multiplier is
    /// taken.
    static void scaleOffset(RocketComponent& component, double multiplier);
};

}  // namespace QtRocket

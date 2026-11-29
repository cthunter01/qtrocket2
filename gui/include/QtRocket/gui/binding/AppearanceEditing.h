#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "QtRocket/gui/binding/ColorBinding.h"
#include "QtRocket/gui/binding/PropertySource.h"
#include "QtRocket/rocket/Appearance.h"
#include "QtRocket/rocket/AppearanceBuilder.h"
#include "QtRocket/rocket/ComponentChangeEvent.h"
#include "QtRocket/rocket/Decal.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Signal.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket
{
class Rocket;
class RocketComponent;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class ComponentSelection;

/// The editing model of the configuration dialog's Appearance tab, its "3D Appearance" part
/// (OpenRocket's AppearancePanel, swing gui/configdialog/AppearancePanel.java:237-283 and 423-892,
/// with core appearance/AppearanceBuilder.java's config listeners): the outside appearance and,
/// when every selected component is an InsideColorComponent, the inside appearance with the two
/// flags of InsideColorComponentHandler ("Use separate appearance for outside and inside", and the
/// appearance of the edges). The "2D Figure Style" part needs no model: ColorBinding over
/// componentColorSource(), the line style's EnumBinding with its null item, and for "Save as
/// default style" the core's Preferences::setDefaultColor() and setDefaultLineStyle() under the
/// main component's className() (Java's simple class name: "R,G,B" in the node componentColors,
/// the style's name in componentStyle), read back along componentClassChain().
///
/// THE BUILDERS. The model is made over the dialog's ComponentSelection, whose components it
/// edits (the main one, whose values the fields show, and the others), and keeps for each of them
/// one outside and one inside AppearanceBuilder (the inside one only when hasInside()), seeded
/// from that component's appearance when the model is made, as Java's panel makes its builder and
/// one builder per config listener (AppearancePanel.java:243-283; C19 of the M5 scouting):
/// - a component with an appearance: a builder of it;
/// - the main component without one (nullopt, "Use default appearance"): a builder of its
///   default, DefaultAppearance::of(main).withoutTexture() (Java's builder holds the default with
///   its built-in texture, which never reaches a component here: DefaultAppearance's invariant);
///   and, as Java's panel does (AppearancePanel.java:761-763, for either section), its shine set to
///   the shine of the main component's outside appearance, or 0.3 for none: the section shows
///   30 % while the box is ticked;
/// - another component without one: a builder of AppearanceBuilder's defaults (grey 187, shine
///   0.3: Java's new AppearanceBuilder(null)).
/// What a section shows is the main component's builder: builder().
///
/// THE EDITS. Every setter (paint, shine, opacity, "Opacity affects texture", scale, offset,
/// center, rotation, edge mode, image) is applied to every selected component's builder of its
/// side, the others first and the main one last (Java's builder forwards each setter to its
/// listeners' builders before it sets itself), and then every component of the side is written
/// its builder's appearance, the others first and the main one last (Java's change listener of the
/// builder, AppearancePanel.java:861-891), inside one freeze of the rocket (one merged event, its
/// source the main component), taken only when the rocket is not frozen already, as
/// ComponentSelection::applyToEach() does. The writes add no undo position: they belong to the
/// dialog's session (ComponentConfigDialog's "Modify <Name>" step), whose Cancel undoes them.
///
/// "USE DEFAULT APPEARANCE" (usesDefault(), setUseDefault()): a section uses the default while the
/// main component has no appearance of that side (has_value(), never Appearance's operator==:
/// Java compares with its default by identity, and an explicit appearance equal to the default,
/// which the examples hold, is the component's own). Ticked (true), each selected component that
/// has an appearance of the side remembers its builder's appearance, its builder takes the
/// component's own default (without texture), and every selected component gets nullopt for that
/// side. Unticked (false), each component without an appearance of the side gets its builder back
/// as it remembered it, and every component is written its builder's appearance. What a
/// component remembers starts as its appearance of the side, or AppearanceBuilder's defaults for
/// none (Java's previousUserSelectedAppearance, AppearancePanel.java:243-246 and 268-271), so
/// that unticking the default of a component that had none gives it the grey defaults, as in
/// Java.
///
/// THE INSIDE FLAGS (hasInside() only): setSeparateInsideOutside() and setEdgesSameAsInside() set
/// the handler's flag of every selected component (Java's handler forwards both to its config
/// listeners), the others first and the main one last, in one freeze; the getters read the main
/// component's.
///
/// NOTHING IS WRITTEN when the model is made or refreshed: it only reads (Java's panel of one
/// component changes nothing when it opens, which the open-design exits' Cancel checks; for a
/// multi-component edit see the deviations).
///
/// LIFETIME. The model holds no component pointer: it keeps the ids of the components, in the
/// selection's order, and the rocket (the document's Rocket object, which an undo or redo loads
/// a state into but never replaces), and looks the components up by id whenever it reads or
/// writes them. It listens to the rocket: after an event that is a TREE or UNDO change it reads
/// every component again by id and seeds its builders anew, as when it was made (refresh());
/// after every event it emits changed(). It ends (isValid() false) when release() is called, when
/// the rocket goes or resets its listeners, and when a refresh does not find the main component
/// any more (an undo of adding it); another component that has gone is left out from then on.
/// Once it has ended, its changed() has no connection left (so every ObjectSelection made over
/// it is invalid, and the bindings drop their writes) and every reader of the components and
/// every setter is a BugError; builder() still gives the last builders.
///
/// THE BINDINGS. The model is an object with a change signal: bind the Appearance tab's fields
/// through an ObjectSelection of it (ObjectSelection::make<AppearanceEditing>(model), kept in the
/// dialog's BindingScope with keepContext()) and the sources below (PropertySource::ofObject()),
/// whose isEnabled is Java's (AppearancePanel.java:646-858: every field of a section but its "Use
/// default appearance" box is disabled while the section uses the default; the edges' choice
/// while the inside and outside are not separate). Listeners that are no binding (the texture
/// combo box, the Edit button) connect to changed() and read builder() and usesDefault().
///
/// Deviations from OpenRocket (each a consequence of the user's decision U3 of 2026-10-17 or a
/// fixed OpenRocket bug; what Java does is printed by tools/openrocket-probes/appearance-editing):
/// - OpenRocket bug 59, fixed: Java's "Use default appearance" in a multi-component edit gives
///   the other components the MAIN component's default as an explicit appearance (a body tube's
///   spiral-wound texture on a fin set, AppearancePanel.java:614-621 with 871-877); here every
///   selected component gets nullopt.
/// - Unticking it gives each component the appearance it remembered itself; Java gives every
///   selected component the main component's previous appearance (AppearancePanel.java:625-628).
/// - OpenRocket bug 60, fixed: Java's "Use default appearance" of the Inside (Right Side) section
///   sets the OUTSIDE appearance of every component to null (AppearancePanel.java:616 and 621,
///   whatever the section) and leaves the inside one an explicit copy of the default; here the
///   inside section's box changes the inside appearance only, and the outside one is kept.
/// - setOpacity() keeps each component's own paint colour: Java's builder sets the opacity of
///   each listener's paint and then forwards the main component's paint (colour and opacity) to
///   them (AppearanceBuilder.java's setOpacity() calls setPaint()).
/// - The inside section writes each component its own builder's appearance: Java's
///   InsideColorComponentHandler.setInsideAppearance() forwards the main component's appearance to
///   its listeners after the panel wrote theirs, so every selected component ends with the main
///   component's inside appearance (the outside setAppearance() forwards nothing).
/// - One write of every component per edit, in one freeze (one event); Java's change listener of
///   the builder writes every component on each change the builder announces, so its "Reset
///   texture transforms" (TextureTransformControls.reset()) writes them five times, where
///   resetTextureTransforms() is one edit.
/// - While a section uses the default, the builder of each component that was ticked holds its
///   own default; Java's give every listener the main component's.
/// - Nothing is written when the model is made. Java's panel, when it opens, sets the main
///   component's two inside flags to their own values (AppearancePanel.java:546-547, the check
///   box's and the combo box's action listeners called by hand), which its handler forwards to
///   every other selected InsideColorComponent: a multi-component edit gives the others the main
///   component's flags as it opens. Here the others keep theirs until a flag is set.
/// - The refresh after a TREE or UNDO change, and the ids, are additions: Java's panel goes with
///   its dialog, which such a change closes (it does here too).
/// Kept as Java: setScaleX(0) and setScaleY(0) give an infinite scale (1 / 0); the shine a section
/// that uses the default shows at the start (above).
///
/// Not copyable or movable (the rocket's slot and an ObjectSelection refer to it); GUI thread only.
/// A slot of changed() must not destroy the model, nor undo, redo or add an undo position (it may
/// run inside an event of the rocket). Another listener of the rocket may destroy it while an
/// edit's event is delivered (a dialog that closes): the edit then returns without touching it.
class AppearanceEditing final
{
public:
    /// The two sections: the outside appearance ("Outside", "Left Side" for a fin set) and the
    /// inside one ("Inside", "Right Side").
    enum class Side
    {
        OUTSIDE,
        INSIDE,
    };

    static constexpr std::array<Side, 2> kAllSides{Side::OUTSIDE, Side::INSIDE};

    /// The model of the components of @p selection (see the class comment); reads them, writes
    /// nothing.
    /// @throws BugError when @p selection is null or invalid
    explicit AppearanceEditing(const std::shared_ptr<ComponentSelection>& selection);

    ~AppearanceEditing();
    AppearanceEditing(const AppearanceEditing&)            = delete;
    AppearanceEditing& operator=(const AppearanceEditing&) = delete;
    AppearanceEditing(AppearanceEditing&&)                 = delete;
    AppearanceEditing& operator=(AppearanceEditing&&)      = delete;

    /// False once the model has ended (see the class comment).
    [[nodiscard]] bool isValid() const noexcept;

    /// Whether the main component and every other selected component were InsideColorComponents
    /// when the model was made (Java: allInsideColor): only then is there an inside section, with
    /// its flags.
    [[nodiscard]] bool hasInside() const noexcept { return m_hasInside; }

    /// The id of the main component.
    [[nodiscard]] const Uuid& mainId() const noexcept { return m_entries.back().id; }

    /// The ids of the selected components the model edits, the others first (in the selection's
    /// order, less the ones that have gone) and the main one last.
    [[nodiscard]] std::vector<Uuid> componentIds() const;

    /// The main component's builder of @p side: what the section shows (Java: the panel's ab or
    /// insideAb).
    /// @throws BugError for Side::INSIDE without hasInside()
    [[nodiscard]] const AppearanceBuilder& builder(Side side) const;

    /// The builder of @p side of the selected component @p id.
    /// @throws BugError when @p id is not one of componentIds(), or for Side::INSIDE without
    ///         hasInside()
    [[nodiscard]] const AppearanceBuilder& builderOf(const Uuid& id, Side side) const;

    /// What the selected component @p id would get back for @p side when the default is unticked
    /// (see the class comment): what it remembered.
    /// @throws BugError as builderOf()
    [[nodiscard]] const Appearance& rememberedOf(const Uuid& id, Side side) const;

    // --------------------------------------------------------------- Use default appearance

    /// Whether the section @p side uses the default: the main component has no appearance of
    /// that side.
    /// @throws BugError once the model has ended, or for Side::INSIDE without hasInside()
    [[nodiscard]] bool usesDefault(Side side) const;

    /// Ticks (true) or unticks (false) "Use default appearance" of @p side (see the class
    /// comment).
    /// @throws BugError as usesDefault()
    void setUseDefault(Side side, bool useDefault);

    // -------------------------------------------------------------------------- the setters

    /// Each: the value set on every selected component's builder of @p side, then every component
    /// of the side written (see the class comment).
    /// @throws BugError once the model has ended, or for Side::INSIDE without hasInside()
    void setPaint(Side side, const Color& paint);
    void setShine(Side side, double shine);
    /// The paint's alpha of each builder, from @p opacity (0 to 1, clamped; AppearanceBuilder).
    void setOpacity(Side side, double opacity);
    void setOpacityAffectsTexture(Side side, bool opacityAffectsTexture);
    /// The texture scales as the fields show them, 1 / scale (AppearanceBuilder::setScaleX()).
    void setScaleX(Side side, double scaleX);
    void setScaleY(Side side, double scaleY);
    void setOffsetU(Side side, double offsetU);
    void setOffsetV(Side side, double offsetV);
    void setCenterU(Side side, double centerU);
    void setCenterV(Side side, double centerV);
    /// The texture rotation, in radians.
    void setRotation(Side side, double rotation);
    void setEdgeMode(Side side, Decal::EdgeMode edgeMode);
    /// The texture's image, by the name of one of the document's decal images (Java: the texture
    /// combo box's setSelectedItem(): "<none>" is nullopt), as the texture combo box, Select file,
    /// the decal editor and Create texture set it.
    void setImage(Side side, std::optional<std::string> image);
    /// Create texture's "Reset texture transforms" (Java: TextureTransformControls.reset(),
    /// AppearancePanel.java:973-984): the scales 1, the offsets 0 and the rotation 0, as one edit.
    void resetTextureTransforms(Side side);

    // -------------------------------------------------------------------- the inside flags

    /// The main component's "Use separate appearance for outside and inside" (for a fin set "for
    /// left and right side(s)").
    /// @throws BugError once the model has ended, or without hasInside()
    [[nodiscard]] bool isSeparateInsideOutside() const;
    /// Sets the flag on every selected component (see the class comment).
    /// @throws BugError as isSeparateInsideOutside()
    void setSeparateInsideOutside(bool separate);

    /// The main component's "Appearance for edges": true for the inside one ("Inside", "Right
    /// Side"), false for the outside one.
    /// @throws BugError as isSeparateInsideOutside()
    [[nodiscard]] bool isEdgesSameAsInside() const;
    /// Sets the flag on every selected component (see the class comment).
    /// @throws BugError as isSeparateInsideOutside()
    void setEdgesSameAsInside(bool edgesSameAsInside);

    // ------------------------------------------------------------------------ the lifetime

    /// Reads every selected component again by id and seeds the builders and what they remember
    /// anew, as when the model was made (the class comment), then emits changed(); a component
    /// that has gone is left out, and the model ends when the main component has gone. Writes
    /// nothing. The model does it itself after a TREE or UNDO change; nothing happens once it has
    /// ended.
    void refresh();

    /// Ends the model (see the class comment), telling nobody: the dialog that closes. Nothing
    /// happens when it has ended already.
    void release() noexcept;

    /// Emitted after every event of the rocket (after the refresh of a TREE or UNDO change), and
    /// after an edit that no event followed (the rocket's events disabled), so that the bindings
    /// and the widgets read what they show again.
    [[nodiscard]] Signal<>& changed() noexcept { return m_changed; }

    // ---------------------------------------------------------- the sources of the bindings

    /// For bindings over an ObjectSelection of the model (see the class comment); a field of the
    /// section @p side, enabled while the section does not use the default.
    [[nodiscard]] static ColorSource                 paintSource(Side side);
    [[nodiscard]] static DoubleSource                shineSource(Side side);
    [[nodiscard]] static DoubleSource                opacitySource(Side side);
    [[nodiscard]] static BoolSource                  opacityAffectsTextureSource(Side side);
    [[nodiscard]] static DoubleSource                scaleXSource(Side side);
    [[nodiscard]] static DoubleSource                scaleYSource(Side side);
    [[nodiscard]] static DoubleSource                offsetUSource(Side side);
    [[nodiscard]] static DoubleSource                offsetVSource(Side side);
    [[nodiscard]] static DoubleSource                rotationSource(Side side);
    [[nodiscard]] static EnumSource<Decal::EdgeMode> edgeModeSource(Side side);

    /// "Use default appearance" of @p side (usesDefault(), setUseDefault()), always enabled.
    [[nodiscard]] static BoolSource useDefaultSource(Side side);

    /// The inside flags; the edges' choice enabled while the inside and outside are separate.
    [[nodiscard]] static BoolSource separateInsideOutsideSource();
    [[nodiscard]] static BoolSource edgesSameAsInsideSource();

private:
    /// A selected component: its id, its builders and what it remembers, by Side.
    struct Entry
    {
        Uuid                                              id;
        std::array<std::unique_ptr<AppearanceBuilder>, 2> builders;
        std::array<std::optional<Appearance>, 2>          remembered;
    };

    /// A selected component found by id, with its entry.
    struct Target
    {
        RocketComponent* component;
        Entry*           entry;
    };

    /// Seeds @p entry from @p component (the class comment); @p isMain: the main component's.
    void seed(Entry& entry, const RocketComponent& component, bool isMain) const;

    /// The selected components found by id, the others first and the main one last.
    /// @throws BugError when the model has ended or the main component is not found
    [[nodiscard]] std::vector<Target> targets();

    /// Calls @p f on every target, in one freeze of the rocket unless it is frozen already; emits
    /// changed() afterwards when no event reached the model.
    void applyToEach(const std::function<void(std::span<const Target>)>& f);

    /// Applies @p change to every builder of @p side, then writes every component of the side.
    void edit(Side side, const std::function<void(AppearanceBuilder&)>& change);

    /// The main component, found by id.
    /// @throws BugError when the model has ended or the main component is not found
    [[nodiscard]] RocketComponent& mainComponent() const;

    /// The entry of @p id.
    /// @throws BugError when there is none
    [[nodiscard]] const Entry& entryOf(const Uuid& id) const;

    /// @throws BugError for Side::INSIDE without hasInside()
    void checkSide(Side side) const;
    /// @throws BugError once the model has ended
    void checkValid() const;

    void componentChanged(const ComponentChangeEvent& event);
    /// Ends the model: the rocket's connection and changed()'s connections go.
    void end() noexcept;

    [[nodiscard]] static std::size_t indexOf(Side side) noexcept
    {
        return side == Side::OUTSIDE ? 0 : 1;
    }

    Rocket* m_rocket;
    /// The others first, in the selection's order, and the main component last.
    std::vector<Entry>                      m_entries;
    bool                                    m_hasInside{false};
    bool                                    m_ended{false};
    std::uint64_t                           m_eventCount{0};
    ComponentChangeSignal::ScopedConnection m_rocketConnection;
    Signal<>                                m_changed;
    /// Expires with the model: an edit learns from it that a listener of its event destroyed
    /// the model.
    std::shared_ptr<const bool> m_lifetime{std::make_shared<const bool>(true)};
};

}  // namespace QtRocket::Gui

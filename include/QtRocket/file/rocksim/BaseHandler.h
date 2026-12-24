#pragma once

#include <concepts>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "QtRocket/file/rocksim/RockSimAppearanceBuilder.h"
#include "QtRocket/file/rocksim/RockSimDensityType.h"
#include "QtRocket/file/simplesax/AbstractElementHandler.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket
{

class DocumentLoadingContext;
class RocketComponent;

/// The base of the handlers of the RockSim import that make a component (OpenRocket's
/// file/rocksim/importt/BaseHandler<C>): what every RockSim part has, its name, its known mass
/// and centre of gravity, its material and its appearance, is read here, and the component the
/// handler makes gets it when the part's element ends.
///
/// closeElement() reads, in RockSim's units (BaseHandler.java:78-113):
/// - <Name>: the component's name (a blank one gives the component's default name);
/// - <KnownMass>, grams, and <KnownCG>, millimetres, both kept as kilograms and metres, no less
///   than 0; <UseKnownCG> "1" then overrides the component's mass and centre of gravity with
///   them, its subcomponents' not (setOverride()), so the two must come before it;
/// - <Density>, no less than 0, and <DensityType> (rockSimDensityTypeFromCode());
/// - <Color>, trimmed and not empty: the component's colour in the 2D figure
///   (RockSimAppearanceBuilder::parseColor());
/// - and every element through the appearance builder (RockSimAppearanceBuilder::
///   processElement()).
/// A number that cannot be read gives "Could not convert <element> value of <content>.  It is
/// expected to be a number." (with two spaces; couldNotConvert()) and nothing else of the element
/// is done. endHandler() makes the density of the element's material QtRocket's
/// (computeDensity()), gives an external component the appearance of the builder (one that is
/// symmetric, with the texture's "preventseam", twice its scale U) and gives the component the
/// material of the element's <Material> (updateComponentMaterial(); the name "" when there is
/// none). The density is kept as computed, so a second endHandler() computes it again from that
/// value, as Java's does (the JUnit tests call it several times).
///
/// The component handlers derive from this class (or from PositionDependentHandler) and make
/// their component in the constructor (newComponent()), attach it to its parent or keep it
/// (attachOrKeep(), keep()), and hand the parts of an <AttachedParts> to an
/// AttachedPartsHandler (attachedPartsHandler()).
///
/// What a handler owns: its component, until it is in the tree (Java's garbage collector keeps
/// a component that was never attached alive as long as its handler: here the handler owns it,
/// keep(), and it dies with the handler, everything attached to it included); and the handler
/// of the element it is reading (keepChildHandler()), until the next one replaces it. A handler
/// lives until the handler that made it makes the next one, or ends.
///
/// Deviations from OpenRocket:
/// - Not a template: getComponent() returns a RocketComponent, which a derived handler
///   narrows to its own class (a covariant return). getComponent(), getMaterialType() and
///   computeDensity() are public (Java: protected; the JUnit tests in the same package call
///   them).
/// - OpenRocket bug 176: a <Color> with fewer than three numbers is an
///   ArrayIndexOutOfBoundsException that Java does not catch (it catches a
///   NumberFormatException only), so the design does not open; and a channel outside 0 to 255
///   is stored as it is. Here both give the warning of a number that cannot be read, and the
///   component keeps the colour it had.
/// - The numbers of KnownMass, KnownCG and Density (and those of PositionDependentHandler and
///   RocketDesignHandler) are read by parseDouble(), which refuses a NaN and an infinity as a
///   text that is no number, the rule of decision L3 of the .ork loader for what a simulation
///   computes with. OpenRocket stores them: a known mass of NaN gives a rocket whose mass is a
///   NaN, an <Xb> of NaN dies of a BugException (see PositionDependentHandler).
/// - The material is looked up in the application's materials of the context (Java: Databases;
///   none, an empty database: every material is the document's) and set on the four classes
///   that have Java's public setMaterial(Material), ExternalComponent, StructuralComponent,
///   RecoveryDevice and ShockCord, when its type is the one the class takes. Java finds the
///   method by reflection and swallows what the call throws, a material of another type
///   included; here the type is checked first, which does the same.
/// - The handler takes a nesting depth (getDepth()), which bounds how deeply a file may nest
///   its parts (AttachedPartsHandler::isNestedTooDeeply()); OpenRocket has no bound.
/// - The component a handler attaches is held to the .ork loader's bounds on the components,
///   the assemblies and the instances of a rocket (fitsLoaderBounds()); OpenRocket has none.
/// - Java's IllegalArgumentException for a null parent cannot happen: the parent is a reference.
class BaseHandler : public AbstractElementHandler
{
public:
    /// Reads the elements common to every part (see the class comment). Never fails.
    [[nodiscard]] Result<void> closeElement(std::string_view element, const Attributes& attributes,
                                            std::string_view content,
                                            WarningSet&      warnings) override;

    /// Gives the component its appearance and its material (see the class comment). Never
    /// fails.
    [[nodiscard]] Result<void> endHandler(std::string_view element, const Attributes& attributes,
                                          std::string_view content, WarningSet& warnings) override;

    /// The component this handler works on (Java: protected abstract C getComponent()).
    [[nodiscard]] virtual RocketComponent& getComponent() = 0;

    /// The type of the material of the component (Java: protected abstract getMaterialType()).
    [[nodiscard]] virtual Material::Type getMaterialType() const = 0;

    /// The density QtRocket's material takes for the RockSim density @p rawDensity of the type
    /// @p type (Java: protected computeDensity()): @p rawDensity / asOpenRocket(@p type).
    /// RockSim gives some streamer materials in cubic units and some G10 in square ones; a
    /// handler may compute it its own way.
    [[nodiscard]] virtual double computeDensity(RockSimDensityType type, double rawDensity);

    /// The density endHandler() computed last (Java: the field density), for the tests.
    [[nodiscard]] double getDensity() const noexcept { return m_density; }

    /// The depth of the component this handler makes, as the file nests it: 2 for a part of a
    /// stage, one more for each <AttachedParts> or <SubAssembly> it stands in (not
    /// OpenRocket's; see AttachedPartsHandler::isNestedTooDeeply()).
    [[nodiscard]] int getDepth() const noexcept { return m_depth; }

    // ------------------------------------------------- Java's public static helpers

    /// Gives @p component the material of the type @p type named @p definedMaterial with the
    /// density @p density (Java: updateComponentMaterial()): createCustomMaterial() set through
    /// the component's setMaterial() when its class has one that takes such a material (see the
    /// class comment). Java tests @p definedMaterial for null, which the handlers never give.
    static void updateComponentMaterial(RocketComponent& component,
                                        std::string_view definedMaterial, Material::Type type,
                                        double density, const DocumentLoadingContext& context);

    /// Overrides the mass and the centre of gravity of @p component with @p mass and @p cg,
    /// those of its subcomponents not, when @p override is true; nothing otherwise (Java:
    /// setOverride()). The order of the setters is Java's: the CG flag, the mass flag, the two
    /// subcomponent flags, the mass and the CG.
    static void setOverride(RocketComponent& component, bool override, double mass, double cg);

    /// The material of the type @p type named @p name with the density @p density (Java:
    /// createCustomMaterial(), Databases.findMaterial()): the application's material of
    /// @p context of that name (compared ignoring case) and density, or a new material of the
    /// document. Without application materials it is always a new one.
    [[nodiscard]] static Material createCustomMaterial(Material::Type type, std::string_view name,
                                                       double                        density,
                                                       const DocumentLoadingContext& context);

    /// Whether a component of @p child's kind may be a child of @p parent (Java: protected
    /// static isCompatible()); when not, unless @p suppressWarnings, the warning "<Java class
    /// name of the kind> can not be attached to <parent's component name>, ignoring
    /// component." ("info.openrocket.core.rocketcomponent.PodSet can not be attached to Nose
    /// Cone, ignoring component.", the Java class name as OpenRocket's Class.getName() gives
    /// it, kept so by decision U-M8-3).
    [[nodiscard]] static bool isCompatible(const RocketComponent& parent, ComponentKind child,
                                           WarningSet& warnings, bool suppressWarnings = false);

    // ----------------------------------------------- QtRocket's helpers for the handlers

    /// Whether @p child, with what stands below it, may become a child of @p parent within the
    /// .ork loader's bounds on a rocket (DocumentConfig: assemblyFits(), componentFits() and
    /// childFits(), asked in this order, as ComponentHandler asks them); when not, the warning of
    /// the bound (LoaderWarnings: tooManyAssemblies(), tooManyComponents(),
    /// tooManyInstances(), with the child's component name). Not OpenRocket's, which has no
    /// bound; a file of RockSim is no less able than an .ork file to name ten thousand parts.
    [[nodiscard]] static bool fitsLoaderBounds(const RocketComponent& parent,
                                               const RocketComponent& child, WarningSet& warnings);

    /// Java's `if (isCompatible(parent, C.class, warnings)) parent.addChild(child);`, with the
    /// loader's bounds asked after the compatibility (fitsLoaderBounds()): true, and @p child
    /// moved into the tree (null afterwards), when it was added; false, with the warning, and
    /// @p child left as it was, when not.
    template <std::derived_from<RocketComponent> C>
    [[nodiscard]] static bool attach(RocketComponent& parent, std::unique_ptr<C>& child,
                                     WarningSet& warnings)
    {
        if (!isCompatible(parent, child->kind(), warnings) ||
            !fitsLoaderBounds(parent, *child, warnings))
        {
            return false;
        }
        addToParent(parent, std::unique_ptr<RocketComponent>(std::move(child)));
        return true;
    }

    /// Java's Double.parseDouble for a number of a part that becomes a dimension, a mass, a
    /// position or a density: DocumentConfig::parseDouble(), and a NaN or an infinity refused
    /// as a text that is no number, with the message `For input string: "<the text,
    /// trimmed>"` (decision L3 of the .ork loader; see the class comment). The failure is
    /// ErrorCode::INVALID_ARGUMENT, which a handler turns into couldNotConvert() where Java
    /// catches the NumberFormatException, and returns, failing the load, where Java does not.
    [[nodiscard]] static Result<double> parseDouble(std::string_view text);

    /// Java's Integer.parseInt (DocumentConfig::parseInt(): nothing trimmed), with its failure.
    [[nodiscard]] static Result<int> parseInt(std::string_view text);

    // The numbers of a part as the try of Java's closeElement() reads them, one call per element:
    // each gives @p set the number of @p content and returns true, or returns false, with
    // nothing set, when @p content is no number (Java: the NumberFormatException, for which the
    // handler adds couldNotConvert()'s warning).

    /// Java's `set(Double.parseDouble(content))` (parseDouble()).
    template <std::invocable<double> F>
    [[nodiscard]] static bool readDouble(std::string_view content, F&& set)
    {
        const Result<double> value = parseDouble(content);
        if (!value)
        {
            return false;
        }
        std::forward<F>(set)(*value);
        return true;
    }

    /// Java's `set(Double.parseDouble(content) / divisor)`: a number of RockSim's units in
    /// QtRocket's, @p divisor one of RockSimCommonConstants' int conversions (Java's double
    /// divided by an int).
    template <std::invocable<double> F>
    [[nodiscard]] static bool readDouble(std::string_view content, int divisor, F&& set)
    {
        return readDouble(content, [&set, divisor](double value) {
            std::forward<F>(set)(value / static_cast<double>(divisor));
        });
    }

    /// Java's `set(Math.max(0, Double.parseDouble(content) / divisor))`: as readDouble(), no
    /// less than 0 (MathUtil::javaMax(), so that -0.0 becomes 0.0 too, as in Java).
    template <std::invocable<double> F>
    [[nodiscard]] static bool readNonNegative(std::string_view content, int divisor, F&& set)
    {
        return readDouble(content, divisor, [&set](double value) {
            std::forward<F>(set)(MathUtil::javaMax(0.0, value));
        });
    }

    /// Java's `set(Integer.parseInt(content))` (parseInt()).
    template <std::invocable<int> F>
    [[nodiscard]] static bool readInt(std::string_view content, F&& set)
    {
        const Result<int> value = parseInt(content);
        if (!value)
        {
            return false;
        }
        std::forward<F>(set)(*value);
        return true;
    }

    /// "Could not convert <element> value of <content>.  It is expected to be a number." (with
    /// two spaces after the first sentence): the warning of every handler of the import for a
    /// number it cannot read, where Java catches the NumberFormatException.
    [[nodiscard]] static std::string couldNotConvert(std::string_view element,
                                                     std::string_view content);

    /// Whether a count of @p count, of fins, tubes or shroud lines, is within the .ork loader's
    /// bound DocumentConfig::kMaxCount; when not, LoaderWarnings::countAboveBound()'s warning.
    /// Not OpenRocket's (decision L6 of the loader).
    [[nodiscard]] static bool countWithinBound(int count, WarningSet& warnings);

    /// Whether @p component may have @p count instances within the .ork loader's bound on the
    /// instances of a rocket (DocumentConfig::instanceCountFits()); when not,
    /// LoaderWarnings::kCountBeyondInstances. Not OpenRocket's.
    [[nodiscard]] static bool instanceCountFits(const RocketComponent& component, int count,
                                                WarningSet& warnings);

protected:
    /// A handler of a component at the depth @p depth (see getDepth()) of a file loaded with
    /// @p context, which must outlive it (Java: BaseHandler(DocumentLoadingContext)).
    BaseHandler(const DocumentLoadingContext& context, int depth);

    /// The context of the load (Java: the protected field context).
    [[nodiscard]] const DocumentLoadingContext& getContext() const noexcept { return *m_context; }

    /// A new component of the class @p C, as Java's constructor makes it: with the default
    /// materials the context's preferences name for its class
    /// (ComponentHandler::applyDefaultMaterials(), as the .ork loader completes its new
    /// components). It is in no tree yet.
    template <std::derived_from<RocketComponent> C>
    [[nodiscard]] std::unique_ptr<C> newComponent() const
    {
        auto component = std::make_unique<C>();
        completeNewComponent(*component);
        return component;
    }

    /// Keeps @p component, which is in no tree, for as long as the handler lives (see the class
    /// comment) and returns it.
    template <std::derived_from<RocketComponent> C>
    C& keep(std::unique_ptr<C> component)
    {
        C& kept = *component;
        m_kept.push_back(std::move(component));
        return kept;
    }

    /// attach(), and keep() when @p component is not attached: true when it was.
    bool attachOrKeep(RocketComponent& parent, std::unique_ptr<RocketComponent> component,
                      WarningSet& warnings);

    /// Hands back the component @p component that keep() keeps, or null when it keeps no such
    /// component; it is the caller's then (RingHandler attaches the ring it read once it knows
    /// what the ring is).
    [[nodiscard]] std::unique_ptr<RocketComponent> releaseKept(const RocketComponent& component);

    /// Makes @p handler the handler of the element being opened, kept until the next one
    /// replaces it, and returns it (the result of openElement()).
    ElementHandler* keepChildHandler(std::unique_ptr<ElementHandler> handler);

    /// The handler of the <AttachedParts> of @p component, at the depth of this handler
    /// (Java: new AttachedPartsHandler(context, component)), kept as keepChildHandler() keeps it.
    ElementHandler* attachedPartsHandler(RocketComponent& component);

    /// Sets the centre of gravity that <UseKnownCG> overrides with (Java: setCG()).
    void setCG(double theCG) noexcept { m_cg = theCG; }

    /// The mass, kilograms, and the centre of gravity, metres, that <UseKnownCG> overrides with
    /// (Java's private fields mass and cg; not Java's accessors: PodHandler gives the pod's
    /// parallel stage the override its pod set gets, as Java's configuration listener does).
    [[nodiscard]] double getMass() const noexcept { return m_mass; }
    [[nodiscard]] double getCG() const noexcept { return m_cg; }

    /// Sets the name of the material of the part (Java: setMaterialName()).
    void setMaterialName(std::string_view content) { m_materialName = content; }

    /// The density type of the part (Java: getDensityType()).
    [[nodiscard]] RockSimDensityType getDensityType() const noexcept { return m_densityType; }

private:
    /// What newComponent() does to the component it made.
    void completeNewComponent(RocketComponent& component) const;

    /// parent.addChild(child), for attach().
    static void addToParent(RocketComponent& parent, std::unique_ptr<RocketComponent> child);

    /// Reads @p element, whose text is @p content, if it is one of the elements of every part
    /// (see the class comment); false when its number cannot be read (Java: the
    /// NumberFormatException), for which closeElement() gives the warning and does nothing more.
    [[nodiscard]] bool closeCommonElement(RocketComponent& component, std::string_view element,
                                          std::string_view content);

    /// The overridden mass, kilograms.
    double m_mass{0.0};
    /// The overridden centre of gravity, metres.
    double m_cg{0.0};
    /// The density of the material in the component.
    double m_density{0.0};
    /// The internal RockSim density type.
    RockSimDensityType m_densityType{RockSimDensityType::ROCKSIM_BULK};
    /// The material name.
    std::string                   m_materialName;
    const DocumentLoadingContext* m_context;
    int                           m_depth;
    RockSimAppearanceBuilder      m_appearanceBuilder;
    /// The components that are in no tree (keep()). Before the handler of the element being
    /// read, which refers to them, so that it ends first.
    std::vector<std::unique_ptr<RocketComponent>> m_kept;
    /// The handler of the element being read (keepChildHandler()).
    std::unique_ptr<ElementHandler> m_childHandler;
};

}  // namespace QtRocket

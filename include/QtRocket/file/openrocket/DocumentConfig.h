#pragma once

#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/FlightConfigurationId.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Strings.h"

namespace QtRocket
{

class RocketComponent;
class Setter;

/// What every handler of the .ork loader shares (OpenRocket's
/// file/openrocket/importt/DocumentConfig): the format versions the loader knows, the table of
/// the components a file can hold, the table of the setters of their parameters, and the
/// helpers that read an enum constant and a number as an .ork file writes them.
///
/// The component table (Java: constructors) makes a component for an element name:
/// createComponent(). It has 22 names for 21 classes, "boosterset" being the old name of a
/// "parallelstage". "rocket" is not among them: a file's one rocket is the document's, and a
/// second <rocket> below it is an unknown element.
///
/// The setter table (Java: setters) has one entry per parameter of a class, under the key
/// "Class:element" with the class's Java name: a setter ("BodyTube:radius"), or the refusal of
/// the element for that class and the classes below it (Java: a null entry; a nose cone has no
/// fore shoulder, so "NoseCone:foreradius" and four more refuse what "Transition:foreradius"
/// would set). findSetter() walks the Java superclasses of a component's kind, nearest first,
/// as ComponentParameterHandler does, and stops at the first class that has an entry. So an
/// entry of a class hides the entry of the same element higher up ("Parachute:preset" before
/// "RocketComponent:preset"), and a booster set finds the entries of AxialStage.
///
/// The loader has no version switch: every element of every format version from 1.0 on is in
/// the one table, the old names next to the new ones (position and axialoffset, fincount and
/// instancecount, rotation and angleoffset, overridesubcomponents and the three flags it sets).
///
/// Deviations from OpenRocket:
/// - The tables are private and reached through createComponent(), componentElements(),
///   findSetter(), setterKeys() and refusedKeys() (Java: two package-private HashMaps). The
///   setters call the components' methods through functions the table makes, not through
///   reflection, so a class with no entry of its own needs none: the walk is over the names
///   componentClassChain() gives.
/// - A setter that is applied to a component of another class than the one of its key throws
///   BugError (Java: a BugException out of Reflection.Method.invoke()). The walk cannot bring
///   that about; only a caller that picks a setter by hand can.
/// - The setters of the instance counts that no component bounds, and of a parachute's line
///   count, refuse a number above kMaxCount (decision L6 of the loader; see IntSetter).
/// - What one file may ask for is bounded (decision U6 of tier 9, the user's numbers): the
///   components of the rocket (kMaxComponents), its flight configurations
///   (kMaxFlightConfigurations), the simulations of the document (kMaxSimulations), the levels
///   of one wind model (kMaxWindLevels) and the warnings of one warning set (kMaxWarnings);
///   and, with numbers that are the loader's own, the stages, booster sets and pod sets among
///   the components (kMaxAssemblies) and the decal images of the document (kMaxDecalImages).
///   What is beyond a bound is ignored with a warning of its own (LoaderWarnings), where the
///   file asks for it. OpenRocket has no bound, and neither had the loader: with the rocket's
///   events on while a file loads, every component, every flight configuration and every
///   simulation that makes one costs time in proportion to what the rocket holds already, and
///   every warning is looked for among those there are, so that the time of a load grew with
///   the square of what a file holds and a megabyte of small elements took minutes to hours.
///   componentCount(), componentFits(), assemblyCount(), assemblyFits() and
///   flightConfigurationCountFits() are the rules of the components and the configurations;
///   the others are asked where they apply (SimulationsHandler, WindHandler, AppearanceHandler,
///   GeneralRocketLoader and FlightDataHandler).
/// - A file cannot give a rocket more than kMaxInstances component instances over all its
///   flight configurations (see kMaxInstances): what would take the rocket beyond that is
///   refused where the file asks for it, by the setters of the instance and fin counts
///   (IntSetter), the cluster setter (ClusterConfigurationSetter), the handler that attaches a
///   component (ComponentHandler) and the two handlers that make a flight configuration
///   (MotorConfigurationHandler, MotorMountHandler). instanceLoad(), instanceCountFits(),
///   childFits() and flightConfigurationFits() are that one rule. OpenRocket has no bound and
///   runs out of memory.
/// - "RocketComponent:id" fails the load for a text that is no UUID, as in Java, with
///   ErrorCode::INVALID_ARGUMENT and the message of Java's exception (Uuid::javaFromString(),
///   which reads ASCII digits only: an id written with the digits of another script or with
///   fullwidth letters loads in OpenRocket and fails the load here).
/// - "RocketComponent:id" refuses an id that another component of the tree has already, with
///   LoaderWarnings::kDuplicateComponentId, and the component keeps the random id it was made with
///   (the id it has, set once more, is accepted). OpenRocket takes the id: two of its
///   components are then equal whenever they are of one class (RocketComponent.equals() is
///   class and id), so that the later one is taken for the earlier wherever the tree is
///   searched (the second of two such body tubes stands at the place of the first, two such
///   motor mounts fly one motor), and when a stage's id is found first on another component
///   the load dies of a ClassCastException in Rocket.copyWithOriginalID(), which
///   OpenRocketDocument.clearUndo() calls at the end of every load. Here a component is told
///   by identity (see RocketComponent), the stages of a copy are found by id
///   (Rocket::copyWithOriginalId(), a BugError for a stage that is not found), and so are a
///   motor configuration's mount and a flight configuration's stage flags: ids that are not
///   unique have no right answer, and a file OpenRocket wrote has none.
/// - attribute() has no counterpart: it is HashMap.get() for an element's attributes, which
///   every handler and setter that reads one needs.
/// - javaClassName() has no counterpart: it is Class.getCanonicalName() of a component, which
///   the warnings of the position setters contain.
/// - configurationId() has no counterpart: it is new FlightConfigurationId(attributes.get(
///   "configid")), which five handlers call for the element of one flight configuration. A
///   configid written with the digits of another script or with fullwidth letters is a UUID
///   for java.util.UUID.fromString() and none for Uuid::javaFromString(): OpenRocket takes
///   the id the digits spell, QtRocket the id made of the text's hash code, so such an id and
///   its ASCII spelling name one configuration there and two here.
/// - findEnum() takes the constants and a function that gives a constant's Java name, where
///   Java takes the enum's class and reflects on it.
/// - stringToDouble() returns a failure with the message of Java's NumberFormatException,
///   where Java throws it.
/// - parseDouble() and parseInt() are Java's own Double.parseDouble and Integer.parseInt, which
///   the handlers call directly: here they return a failure with the message of the
///   NumberFormatException, so that every handler that lets one fail the load says what Java
///   says. parseInt() reads ASCII digits only; Integer.parseInt also takes the decimal digits
///   of other scripts (the fullwidth "12" is 12 there and a failure here).
/// - parseFiniteDouble() and isSupportedVersion() have no counterpart: the first is the
///   loader's rule for a number it must not apply when it is not finite, the second the loop
///   OpenRocketHandler makes over SUPPORTED_VERSIONS.
class DocumentConfig final
{
public:
    DocumentConfig() = delete;

    /// The format versions the loader knows, oldest first (SUPPORTED_VERSIONS). A file of
    /// another version is read all the same, with a warning. (The saver writes the newest of
    /// them at most: keep the two in step.)
    static constexpr std::array<std::string_view, 12> kSupportedVersions{
        "1.0", "1.1", "1.2", "1.3", "1.4", "1.5", "1.6", "1.7", "1.8", "1.9", "1.10", "1.11"};

    /// What turns a version "major.minor" into the integer the loader compares
    /// (FILE_VERSION_DIVISOR): major * 100 + minor, so 101 is "1.1" and 110 is "1.10". The
    /// integer divided by it is the major version and the remainder the minor one. This is the
    /// one constant of its kind: a saver takes it from here (OpenRocketSaver has an equal one
    /// of its own, which a JUnit test compares with this).
    static constexpr int kFileVersionDivisor = 100;

    /// The largest count a file may set where the component has no bound of its own (decision
    /// L6 of the loader): the instances of a launch lug, a rail button, a centering ring or
    /// bulkhead, a pod set and a booster set, and the lines of a parachute. A larger number is
    /// refused with LoaderWarnings::countAboveBound(). OpenRocket has no such bound; with the
    /// rocket's events on while a file loads, a count of two thousand million would make the
    /// loader build that many instances at every later change.
    static constexpr int kMaxCount = 10000;

    /// The most component instances a file may give a rocket, counted over all its flight
    /// configurations: instanceLoad(). A deviation that extends decision L6, whose bound holds
    /// for each count by itself while the counts multiply: every instance of a component
    /// holds every instance of each of its children, and every flight configuration of the
    /// rocket, the default one too, keeps a map with an entry per instance, which it builds
    /// anew at every change of the rocket (FlightConfiguration::update()), the rocket's events
    /// being on while a file loads. A pod set of 10000 instances with a launch lug of 10000
    /// instances, 324 bytes of a file, are 10^8 instances; inner tubes in a "9-grid" cluster
    /// nested nine deep are 9^9, with no number above 9 in the file; 800 empty
    /// <motorconfiguration/> elements beside one launch lug of 10000 instances are 8 * 10^6.
    /// Each of them ended a load in std::bad_alloc or in gigabytes of memory, and OpenRocket's
    /// in an OutOfMemoryError. So whatever would take the load above this number is refused
    /// with a warning where the file asks for it, and nothing is set.
    ///
    /// The number is ten times kMaxCount: a single count of kMaxCount stays allowed in a rocket
    /// of up to eight flight configurations beside the default one (measured in a release
    /// build: about 450 bytes and 150 ns per instance and change). The largest of the 63 designs
    /// of the repository reaches 180 (its instances times its flight configurations).
    ///
    /// What this bounds, and kMaxFlightConfigurations with it, is what ONE change of the rocket
    /// costs, not how many changes a file makes: every element that sets a value on a
    /// component is a change that every flight configuration answers, and their number is
    /// limited by the size of the file alone. Measured in a release build: with 999 flight
    /// configurations and 92 components, which lie inside this bound, one <length> element
    /// costs 54 ms (about 590 ns per instance and change), so that a design of 153 kB with
    /// 4000 of them loads in 244 s and one of a megabyte would take about 45 minutes; without
    /// any flight configuration one such element costs 1.45 ms at 1000 components and 15 to
    /// 20 ms at 3000. A budget on the work of a whole load, and what is refused when it is
    /// spent, is not decided (the measurements are in
    /// tests/core/file/openrocket/loader_bounds_tests.cpp).
    static constexpr std::uint64_t kMaxInstances = 100000;

    /// The most components a file may give a rocket: componentCount(), the rocket itself not
    /// counted (decision U6 of tier 9, with the number of decision D5 of 2026-10-14: a
    /// thousand, where it was ten thousand). A component that would be one more is ignored
    /// with everything in it and the warning LoaderWarnings::tooManyComponents()
    /// (ComponentHandler, which asks componentFits()). OpenRocket has no bound.
    ///
    /// Every component a file attaches and every value it sets on one is a change of the
    /// rocket, which every flight configuration answers by building its instances anew, and
    /// at which every component finds its place again. The time to read N components grows
    /// with N squared for components inside one tube and with nearly N cubed for body tubes
    /// side by side, each of which finds its place behind the one before it by looking for
    /// itself among its siblings (RocketComponent::setAfter() and getChildPosition(), as
    /// OpenRocket's ArrayList.indexOf()). The bound ends that growth. Measured in a release
    /// build, whole designs through GeneralRocketLoader (2026-10-09): mass components in one
    /// tube 1250: 3.3 s, 2500: 25 s, 5000: 59 s, 10000: 191 to 301 s; body tubes side by side
    /// 625: 2.4 s, 1250: 12 s, 2500: 65 s, 5000: 264 s, 10000: 1824 s, which was half an hour
    /// at the first bound. At this one (2026-10-15, the same build, a machine at a load of 16
    /// to 22): 999 body tubes side by side 2.1 to 3.4 s, 998 mass components in one tube
    /// 1.6 s; 10000 of either, which the bound cuts off at a thousand, take as long.
    /// Stages, booster sets and pod sets grow faster still and have a bound of their own,
    /// kMaxAssemblies. (The measurements are the DISABLED_ tests of
    /// tests/core/file/openrocket/loader_bounds_tests.cpp.) The largest of the 63 designs of
    /// the repository has 53 components ("Two stage high power rocket").
    static constexpr std::size_t kMaxComponents = 1000;

    /// The most stages, booster sets and pod sets a file may give a rocket together:
    /// assemblyCount(), the rocket itself not counted. One that would be one more is ignored
    /// with everything in it and the warning LoaderWarnings::tooManyAssemblies()
    /// (ComponentHandler, which asks assemblyFits()). OpenRocket has no bound, and the number
    /// is the loader's own: decision U6 of tier 9 names the components, not these kinds.
    ///
    /// An assembly costs far more than another component. At every change of the rocket each
    /// stage finds its place again (ComponentAssembly::update()), and for that walks back over
    /// every sibling in front of it that is not active, asking each through the flight
    /// configuration and the rocket's stage list (RocketComponent::setAfter(), as
    /// OpenRocket's); an empty stage is not active. Measured in a release build, whole designs
    /// through GeneralRocketLoader: empty stages 250: 0.085 s, 500: 0.9 s, 1000 (8 kB of a
    /// file): 11 to 13 s, 2000: 139 to 165 s, 3000 (24 kB): 607 s, that is with the power 3.4
    /// to 3.7 of their number, so that the thousand that kMaxComponents allows would take 11
    /// to 13 s (and the ten thousand of its first number about ten hours); stages of one tube 100:
    /// 0.024 s, 250: 0.23 s, 500: 1.75 s, 2000: 195 s; booster sets on one tube 100: 0.06 s, 500: 6
    /// to 8 s, 1000: 61 to 74 s; pod sets 100: 0.05 s, 500: 4 s, 1000: 37 s. A hundred of any of
    /// these kinds load in 0.06 s at the most. The 63 designs of the repository have at most 4
    /// stages, 2 pod sets and 1 booster set.
    static constexpr std::size_t kMaxAssemblies = 100;

    /// The most flight configurations a file may give a rocket, the default one not counted
    /// (Rocket::getFlightConfigurationCount(); decision U6 of tier 9). What would make one
    /// more is ignored with a warning of its own: a <motorconfiguration>
    /// (MotorConfigurationHandler), a <motor> (MotorMountHandler) and a simulation that names
    /// an id the rocket lacks or none at all (SingleSimulationHandler); they ask
    /// flightConfigurationCountFits(). An element of a configuration the rocket has is read as
    /// ever. OpenRocket has no bound.
    ///
    /// A new flight configuration is a change of the rocket that every configuration there is
    /// answers, so the time to read N of them grows with N squared (and with the components of
    /// the rocket). No design of the repository names more than 6.
    static constexpr std::size_t kMaxFlightConfigurations = 1000;

    /// The most simulations a file may give a document (decision U6 of tier 9). A <simulation>
    /// beyond it is ignored with everything in it and the warning
    /// LoaderWarnings::tooManySimulations() (SimulationsHandler). OpenRocket has no bound. A
    /// simulation without stored data costs about 5 kB of memory. No design of the repository
    /// has more than 9.
    static constexpr std::size_t kMaxSimulations = 10000;

    /// The most levels the multi-level wind model of one <wind> element may get (decision U6
    /// of tier 9). A <windlevel> beyond it is ignored with the warning
    /// LoaderWarnings::tooManyWindLevels() (WindHandler). OpenRocket has no bound; a level that
    /// is lower than those before it is put in front of them, so that levels from the highest
    /// down are read in a time that grows with the square of their number. No design of the
    /// repository has a model of more than 3 levels.
    ///
    /// The bound holds for one <wind> element, and every simulation has a model of its own: it
    /// does not bound the levels of a document, which kMaxSimulations times this number, and
    /// before that the size of the document, limit. Measured in a release build: 100
    /// simulations of 10000 levels each (76 MB of XML) load in 6.8 s and take 2.0 GB, 330 of
    /// them (250 MB of XML, a gzip stream of 8.8 MB) in 22 s and 6.5 GB, about 2 kB a level
    /// with the parsed document. A bound on the levels of a whole document is not decided.
    static constexpr std::size_t kMaxWindLevels = 10000;

    /// The most decal images a file may give a document: the images of the document's
    /// registry (OpenRocketDocument::getDecalImageCount()). A <decal> that would make one more
    /// is ignored with the warning LoaderWarnings::tooManyDecalImages() (AppearanceHandler); a
    /// decal of an image the document has already is read as ever, however many components
    /// use it. OpenRocket has no bound, and the number is the loader's own (decision U6 of tier
    /// 9 does not name the decals).
    ///
    /// The registry looks through all its images for every new one, twice (for the image of
    /// the same file and for a name no image has: DecalRegistry::getDecalImage(), as
    /// OpenRocket's), so the time to read N decals of N images grows with N squared. Measured
    /// in a release build: 3750 images 1.5 s, 7500: 6.3 s, 15000 (874 kB of plain XML): 28 to
    /// 43 s, 30000 (a gzip stream of 76 kB): 81 s; 15000 decals of one image: 0.03 s. A
    /// thousand images load in about 0.1 s. The 63 designs of the repository name at most 6.
    static constexpr std::size_t kMaxDecalImages = 1000;

    /// The most warnings one warning set of a load keeps: the set of the load itself
    /// (GeneralRocketLoader, LoadedDocument::warnings) and, each by itself, the stored
    /// warnings of the flight data of a simulation (FlightDataHandler). When one more would be
    /// added the set gets one last warning, LoaderWarnings::tooManyWarnings() or
    /// tooManyStoredWarnings(), and every later one is dropped (MessageSet::setCapacity()), so
    /// such a set holds at most kMaxWarnings + 1 warnings. Decision U6 of tier 9; OpenRocket
    /// has no bound. A set looks through all it holds before it adds a warning, as Java's
    /// does, and a file can have a warning of its own with every few bytes (an element nobody
    /// knows), so the time of a load grew with the square of the number of its warnings. No
    /// design of the repository gives more than 6 warnings or stores more than 3.
    static constexpr std::size_t kMaxWarnings = 1000;

    /// The element names of the components a file can hold (the keys of Java's constructors),
    /// sorted: the 22 names createComponent() knows.
    [[nodiscard]] static std::span<const std::string_view> componentElements() noexcept;

    /// A new component of the class the component table has for @p element, as its default
    /// constructor makes it, or null when the table has no such element (Java:
    /// constructors.get(element), then newInstance()). The name is compared exactly. "stage"
    /// is an AxialStage, "boosterset" and "parallelstage" a ParallelStage; "rocket" has no
    /// entry, although componentKindFromXmlName() knows it.
    ///
    /// Java's constructors take a new component's materials from the application's
    /// preferences; here a new component has the built-in defaults (see ExternalComponent),
    /// and ComponentHandler, which makes the components of a file, gives it the defaults of
    /// the loading context's preferences (ComponentFactory::applyDefaultMaterials()).
    [[nodiscard]] static std::unique_ptr<RocketComponent> createComponent(std::string_view element);

    /// What the walk along a component's classes found for an element.
    struct SetterLookup
    {
        /// The setter to apply; null when the element is refused or no class knows it.
        const Setter* setter{nullptr};
        /// The Java name of the class whose entry ended the walk ("Transition" for the shape
        /// of a nose cone); empty when no class of the chain has an entry for the element.
        std::string_view owner;

        /// Whether a class of the chain refuses the element (Java: a null entry).
        [[nodiscard]] bool isRefused() const noexcept
        {
            return setter == nullptr && !owner.empty();
        }
    };

    /// The setter of the parameter element @p element for a component of @p kind (the search
    /// of ComponentParameterHandler.closeElement()): for each class of
    /// componentClassChain(kind), nearest first, the entry "Class:element" of the setter table;
    /// the first class that has one ends the walk, with its setter or with its refusal. The
    /// name is compared exactly.
    ///
    /// The caller applies the setter, and for a null setter, refused or unknown alike, adds
    /// OpenRocket's warning "Unknown parameter type '<element>' for <component name>,
    /// ignoring.".
    [[nodiscard]] static SetterLookup findSetter(ComponentKind kind, std::string_view element);

    /// The keys of the setter table that have a setter ("BodyTube:radius"), sorted.
    [[nodiscard]] static std::vector<std::string_view> setterKeys();

    /// The keys of the setter table that refuse their element (Java: the null entries), sorted:
    /// the five of NoseCone.
    [[nodiscard]] static std::vector<std::string_view> refusedKeys();

    /// What the instance maps of a rocket hold, as far as a file decides it: the number of
    /// instances of all the components of the tree @p component stands in, times the number of
    /// flight configurations of its rocket, the default one counted. A component has as many
    /// instances as the instance counts (RocketComponent::getInstanceCount()) from the root
    /// down to itself multiply to: a launch lug of 3 instances on the body tube of a pod set
    /// of 2 has 6. Every component counts, also one in a stage that no configuration flies.
    /// A tree whose root is no rocket has one configuration. The arithmetic saturates: a
    /// number beyond 2^64 - 1 is that number.
    [[nodiscard]] static std::uint64_t instanceLoad(const RocketComponent& component);

    /// Whether instanceLoad() stays within kMaxInstances when @p component has @p count
    /// instances. A count that is not above the one the component has always fits: a file may
    /// make a rocket smaller, also one that is beyond the bound already.
    [[nodiscard]] static bool instanceCountFits(const RocketComponent& component, int count);

    /// Whether instanceLoad() stays within kMaxInstances when @p child, with what stands below
    /// it, becomes a child of @p parent.
    [[nodiscard]] static bool childFits(const RocketComponent& parent,
                                        const RocketComponent& child);

    /// Whether instanceLoad() stays within kMaxInstances when the rocket @p component belongs
    /// to gets one more flight configuration.
    [[nodiscard]] static bool flightConfigurationFits(const RocketComponent& component);

    /// How many components the tree has that @p component stands in, its root not counted (the
    /// rocket, or whatever is at the top of a tree without one). A component is one whatever
    /// its instance count is.
    [[nodiscard]] static std::size_t componentCount(const RocketComponent& component);

    /// Whether componentCount() stays within kMaxComponents when @p child, with what stands
    /// below it, becomes a child of @p parent.
    [[nodiscard]] static bool componentFits(const RocketComponent& parent,
                                            const RocketComponent& child);

    /// How many assemblies (stages, booster sets and pod sets: isAssembly() of the kind) the
    /// tree has that @p component stands in, its root not counted.
    [[nodiscard]] static std::size_t assemblyCount(const RocketComponent& component);

    /// Whether assemblyCount() stays within kMaxAssemblies when @p child, with what stands
    /// below it, becomes a child of @p parent. A child that is no assembly and holds none
    /// always fits.
    [[nodiscard]] static bool assemblyFits(const RocketComponent& parent,
                                           const RocketComponent& child);

    /// Whether the rocket @p component belongs to has fewer flight configurations than
    /// kMaxFlightConfigurations, the default one not counted, so that a file may give it one
    /// more. A tree whose root is no rocket has none.
    [[nodiscard]] static bool flightConfigurationCountFits(const RocketComponent& component);

    /// The attribute @p name of an element, or nullopt when the element has none (Java:
    /// attributes.get(name), null when absent). The name is compared exactly. The view is into
    /// @p attributes.
    [[nodiscard]] static std::optional<std::string_view> attribute(
        const ElementHandler::Attributes& attributes, std::string_view name);

    /// The flight configuration an element is for, as its attribute "configid" names it (Java:
    /// new FlightConfigurationId(attributes.get("configid"))): a new random id when the element
    /// has no such attribute or an empty one, the id the text gives when it is a UUID as
    /// java.util.UUID.fromString() reads one, and otherwise the id OpenRocket makes of any
    /// other text, new UUID(0, text.hashCode()) (the files of the oldest formats number their
    /// configurations with short texts). See FlightConfigurationId::fromString().
    ///
    /// The result can be one of the two reserved ids, when the file spells out its key:
    /// FlightConfigurationId::errorId(), which is not valid, and defaultValueId(). In Java
    /// neither can come out of a text (see FlightConfigurationId); each handler says what it
    /// does with them.
    [[nodiscard]] static FlightConfigurationId configurationId(
        const ElementHandler::Attributes& attributes);

    /// The canonical name of the Java class of @p component, as three warnings of the position
    /// setters have it (Java: c.getClass().getCanonicalName()):
    /// "info.openrocket.core.rocketcomponent." and className() of the component's kind, e.g.
    /// "info.openrocket.core.rocketcomponent.TrapezoidFinSet".
    [[nodiscard]] static std::string javaClassName(const RocketComponent& component);

    /// The name of the Java class of the kind @p kind, as javaClassName(const RocketComponent&)
    /// gives it for a component of that kind. For the classes of components, all of them
    /// top-level classes, Class.getName() is the canonical name too: the RockSim import's
    /// warnings name the class of a component that is not attached this way (Java:
    /// BaseHandler.isCompatible(), child.getName()), e.g.
    /// "info.openrocket.core.rocketcomponent.PodSet".
    [[nodiscard]] static std::string javaClassName(ComponentKind kind);

    /// Whether @p version is one of kSupportedVersions, compared exactly ("1.10" is, "1.1 "
    /// and "01.1" are not).
    [[nodiscard]] static bool isSupportedVersion(std::string_view version) noexcept;

    /// The constant of @p constants whose Java name, as @p javaName gives it ("NOT_SIMULATED"),
    /// is written @p name in an .ork file, or nullopt when there is none (findEnum()): the
    /// name with its ASCII letters in lower case and without its underscores equals @p name
    /// trimmed as String.trim() trims (see Strings::orkEnumNameMatches()), so "notsimulated"
    /// and " notsimulated " match and "NOT_SIMULATED" and "not_simulated" do not. The first such
    /// constant in the order of @p constants is returned, as Java returns the first in declaration
    /// order. No @p name (Java: null) finds nothing. @p javaName may return a view, a reference
    /// or a string of its own.
    template <std::ranges::forward_range Constants, class JavaName>
        requires std::convertible_to<
            std::invoke_result_t<JavaName&, const std::ranges::range_value_t<Constants>&>,
            std::string_view>
    [[nodiscard]] static std::optional<std::ranges::range_value_t<Constants>> findEnum(
        std::optional<std::string_view> name, const Constants& constants, JavaName javaName)
    {
        if (!name.has_value())
        {
            return std::nullopt;
        }
        for (const auto& constant : constants)
        {
            // The name is compared in the expression that makes it: a std::string that the
            // function returns by value lives exactly that long, and a view of it kept in a
            // variable would dangle.
            if (Strings::orkEnumNameMatches(*name, std::invoke(javaName, constant)))
            {
                return constant;
            }
        }
        return std::nullopt;
    }

    /// A number as the flight data of an .ork file writes it (stringToDouble()): "NaN", "Inf"
    /// and "-Inf", each compared ignoring case and without trimming, are a NaN and the two
    /// infinities; anything else is what parseDouble() makes of it, with its failure. No text
    /// (Java: null) fails with ErrorCode::INVALID_ARGUMENT and "null string".
    [[nodiscard]] static Result<double> stringToDouble(std::optional<std::string_view> text);

    /// Java's Double.parseDouble (Strings::javaParseDouble(): white space trimmed, "NaN",
    /// "Infinity", hexadecimal and "1.5d" included; "Inf" is no number here), for the handlers
    /// that call it without catching what it throws. The failure is
    /// ErrorCode::INVALID_ARGUMENT (a NumberFormatException is an IllegalArgumentException,
    /// which fails a load with "Exception loading stream: " and the message) with Java's
    /// message:
    /// - "empty String" for a text that trims to nothing;
    /// - "multiple points" when the digits and points that start the number, after one sign,
    ///   hold a second point ("1..2", "0.0.0", "1.2.3e5"), unless the number starts as "NaN",
    ///   "Infinity" or a hexadecimal one does;
    /// - else `For input string: "<the text, trimmed>"`.
    /// A handler that fails the load passes the message on under the error code its own rule
    /// asks for. A missing text is not this function's case: Double.parseDouble(null) is a
    /// NullPointerException in Java, which each handler answers for itself.
    [[nodiscard]] static Result<double> parseDouble(std::string_view text);

    /// Java's Integer.parseInt (Strings::parseInt(): one optional sign and ASCII digits, nothing
    /// trimmed, within the int range). The failure is ErrorCode::INVALID_ARGUMENT with Java's
    /// message: `For input string: "<the text as it is>"` for every text that is no int ("",
    /// " 4", "+", "1.0", "2147483648"), and "Cannot parse null string" for no text (Java: null,
    /// a missing attribute).
    [[nodiscard]] static Result<int> parseInt(std::optional<std::string_view> text);

    /// What Java's Double.parseDouble makes of @p text when that is a finite number, and
    /// nullopt for a text that is no number, a NaN or an infinity. This is how a handler reads
    /// a number that a simulation run takes as its input (a simulation option, a delay, an
    /// altitude): OpenRocket stores an infinity it reads there and then fails in the flight,
    /// while QtRocket's loader does not apply a value that is not finite; the handler adds the
    /// warning it has for an unreadable value. The one infinity a file may hold, the ejection
    /// delay of a plugged motor, is the motor handler's own business.
    [[nodiscard]] static std::optional<double> parseFiniteDouble(std::string_view text) noexcept;
};

}  // namespace QtRocket

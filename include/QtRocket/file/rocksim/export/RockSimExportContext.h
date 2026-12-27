#pragma once

#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket
{

class RocketComponent;

// The defects of OpenRocket's RockSim export for which the export gives a save warning, by their
// markers until they have numbers (each marker stays on one line):
// clang-format off
// OpenRocket bug (to be numbered): Rail buttons are left out of the RockSim export without a word
// OpenRocket bug (to be numbered): An override that covers subcomponents is lost in the export
// OpenRocket bug (to be numbered): A launch lug of several instances is exported as one
// OpenRocket bug (to be numbered): A simulation's engines are filed by a stage number that counts parallel stages
// OpenRocket bug (to be numbered): The export leaves motors out without telling (a fourth stage, a motor that never ignites)
// OpenRocket bug (to be numbered): The components inside a mass component are left out of the RockSim export without a word
// OpenRocket bug (to be numbered): A mass override of the rocket itself is lost in the export
// OpenRocket bug (to be numbered): A stage's override that does not cover its subcomponents is exported as that of the whole stage
// clang-format on

/// The state of one RockSim export (OpenRocket's file/rocksim/export/RockSimExportContext): what
/// links the motor mounts and recovery devices of the design to the serial numbers of the RockSim
/// parts made for them. RockSim writes each member of a cluster or of a component assembly as a
/// part of its own, so one mount of the design can have several serial numbers.
///
/// Java's three maps and five methods, by component id (a context never holds a component):
/// registerMotorMount() and registerRecoveryDevice() file a serial number under the id of the
/// SOURCE component (the component of the design a split copy was made from, or the component
/// itself), getMotorMountSerialNumbers() and getRecoveryDeviceSerialNumbers() read by the id
/// given, as it is, and registerSplitComponentTree() says which copy stands for which source.
///
/// QtRocket's additions, which an export needs in one place:
/// - The serial numbers. Java counts them in a static field of BasePartDTO (currentSerialNumber,
///   BasePartDTO.java:48), which RockSimSaver resets before and after each export under a lock on
///   the class (RockSimSaver.java:104-116). Here the counter is the context's: nextSerialNumber()
///   gives 1, 2, 3, ... in each export (BasePartDTO.java:112 and :122), and lastSerialNumber()
///   the last one given, 0 when none was (BasePartDTO.getCurrentSerialNumber(), :391-393, which
///   RockSimSaver.java:154 writes as the design's LastSerialNumber). So two exports never share
///   a counter, and Java's lock is not ported.
/// - The export's warnings (warnings()): what the export leaves out or writes in a way a reader
///   may not take, in the order it meets them. Their texts are QtRocket's own English, made by
///   the static functions here, so that the tests pin them in one place. A WarningSet keeps one
///   of equal texts: two stages of one name that are left out give one warning.
class RockSimExportContext final
{
public:
    /// The save warning for an export in which a number is NaN or an infinity (RockSimXmlWriter::
    /// wroteNonFinite()). An element that holds one number writes an infinity as INF or -INF; the
    /// lists of numbers, the wind tables and a fin's PointList, as Java's Infinity or -Infinity.
    static constexpr std::string_view kNonFiniteNumbers =
        "The RockSim file holds numbers that are not finite (NaN, INF or -INF); RockSim and "
        "QtRocket may not open it.";

    /// The reasons of motorLeftOut(), in the order the export asks for them.
    static constexpr std::string_view kMotorNeverIgnites{"it never ignites"};
    static constexpr std::string_view kMotorMountNotInFile{"its mount is not in the file"};
    static constexpr std::string_view kMotorStageBeyondThird{"its stage is beyond the third"};

    RockSimExportContext() = default;

    // ---- the serial numbers

    /// The serial number of the next part: 1 for the first part of the export, then 2, 3, ...
    /// (Java: currentSerialNumber++).
    [[nodiscard]] int nextSerialNumber() noexcept { return m_nextSerialNumber++; }

    /// The serial number given last, 0 when none was given (Java: getCurrentSerialNumber();
    /// "Zero means 'no associated component' in RockSim references").
    [[nodiscard]] int lastSerialNumber() const noexcept { return m_nextSerialNumber - 1; }

    // ---- Java's five methods

    /// Records the RockSim part @p serialNumber as a physical motor mount made for the component
    /// @p mountId (Java: registerMotorMount(MotorMount, int)): filed under the id of its source
    /// when @p mountId is a split copy's.
    void registerMotorMount(const Uuid& mountId, int serialNumber);

    /// Every RockSim part made for the motor mount @p mountId of the design, in the order they
    /// were registered (the serial numbers' order); empty when there is none (Java:
    /// getMotorMountSerialNumbers(MotorMount)). The id is looked up as it is, as in Java.
    [[nodiscard]] std::vector<int> getMotorMountSerialNumbers(const Uuid& mountId) const;

    /// Records the RockSim part @p serialNumber as a physical recovery device made for the
    /// component @p componentId (Java: registerRecoveryDevice(RocketComponent, int)): filed under
    /// the id of its source when @p componentId is a split copy's.
    void registerRecoveryDevice(const Uuid& componentId, int serialNumber);

    /// Every RockSim part made for the recovery device @p componentId of the design, in the
    /// order they were registered; empty when there is none (Java:
    /// getRecoveryDeviceSerialNumbers(RocketComponent)). The id is looked up as it is.
    [[nodiscard]] std::vector<int> getRecoveryDeviceSerialNumbers(const Uuid& componentId) const;

    /// Says that the temporary tree @p copy stands for the tree @p source it was split from:
    /// @p copy's id resolves to @p source's source from now on, and so, pairwise, do the children
    /// the two have at the same place, down the trees (Java: registerSplitComponentTree(); the
    /// export uses it for clustered mounts, pods and parallel stages, which RockSim expands into
    /// physical parts).
    void registerSplitComponentTree(const RocketComponent& source, const RocketComponent& copy);

    // ---- the warnings

    /// The export's warnings, in the order they were given.
    [[nodiscard]] WarningSet&       warnings() noexcept { return m_warnings; }
    [[nodiscard]] const WarningSet& warnings() const noexcept { return m_warnings; }

    /// The save warning for a direct stage of the rocket beyond the third, named @p name: "The
    /// stage '<name>' was left out of the RockSim file: the format holds three stages."
    [[nodiscard]] static std::string stageLeftOut(std::string_view name);

    /// The save warning for a component, named @p name, of a kind the export makes no part of
    /// where it is: "The component '<name>' was left out of the RockSim file: the format has no
    /// place for it there." The first defect named above this class (fixed): Java's chains of
    /// instanceof tests end without an else, so a child of a kind they do not test for is left
    /// out without a word. In a design a user can make that is a rail button on a body tube
    /// (every other parent whose children the export takes admits only kinds its chain has a
    /// branch for); the final else of every chain gives the warning. The sixth defect (fixed by
    /// the same warning): the export takes no child of a mass component, which admits every
    /// internal component; MassObjectDto gives the warning for each component below it.
    [[nodiscard]] static std::string componentLeftOut(std::string_view name);

    /// The save warning for a component, named @p name, whose mass or CG override covers its
    /// subcomponents: "The override of '<name>' covers its subcomponents, which the RockSim file
    /// cannot say: they are exported with their own masses." See warnOfSubcomponentOverride().
    [[nodiscard]] static std::string subcomponentOverride(std::string_view name);

    /// The save warning for a launch lug, named @p name, of @p count instances: "The launch lug
    /// '<name>' has <count> instances; the RockSim file holds one." The third defect named above
    /// this class (fixed by the warning; the file holds one lug, as Java writes it).
    [[nodiscard]] static std::string launchLugInstances(std::string_view name, int count);

    /// Gives the warning subcomponentOverride() of @p component when it has at least one child
    /// and its mass override covers its subcomponents (isMassOverridden() and
    /// isSubcomponentsOverriddenMass()) or its CG override does (isCGOverridden() and
    /// isSubcomponentsOverriddenCG()). The second defect named above this class (fixed by the
    /// warning): RockSim has an override of a part and none that stands for the parts inside it,
    /// so Java exports the component with its override and each of its subcomponents with its
    /// own mass and CG, without a word, and the file's rocket is heavier than the design's.
    ///
    /// Every chain that takes the children of a component calls this for each child before it
    /// makes the child's part: for the component of the design, before a cluster, a pod set or
    /// a parallel stage is split, so never for a split copy named "<name> #<n>" (the children
    /// of the split copies keep their names, and a WarningSet keeps one of equal texts).
    /// RockSimSaver calls it for the rocket itself, whose Override tab a user can set too and
    /// whose overrides have no element in the file at all.
    ///
    /// Not asked:
    /// - the rocket's direct stages: a stage's override is the design's known mass or CG of its
    ///   stage, which the import reads as one that covers the stage's subcomponents (one that
    ///   does not cover them has a warning of its own, stageOverride());
    /// - a mass object, for which this function gives no warning: the components inside a mass
    ///   component are not in the file (componentLeftOut() names them), so none of them is
    ///   exported with its own mass, and the known mass the file holds for the mass component is
    ///   the one that stands for them.
    void warnOfSubcomponentOverride(const RocketComponent& component);

    /// The save warning for a mass override of the rocket itself, named @p name, that does not
    /// cover its subcomponents: "The mass override of the rocket '<name>' was left out of the
    /// RockSim file: the format has no place for it." The seventh defect named above this class
    /// (fixed by the warning): the design adds the override's mass to that of its parts, and Java
    /// exports the parts alone, without a word. (One that covers its subcomponents gives
    /// subcomponentOverride(), and so does a covering CG override. A CG override of the rocket
    /// that does not cover them changes nothing in the design, as the rocket has no mass of its
    /// own, and gives no warning.) RockSimSaver gives it.
    [[nodiscard]] static std::string rocketOverride(std::string_view name);

    /// The save warning for a direct stage of the rocket, named @p name, that holds parts and
    /// has a mass or CG override that does not cover them: "The override of the stage '<name>'
    /// does not cover its subcomponents; the RockSim file holds it as that of the whole stage."
    /// The eighth defect named above this class (fixed by the warning; the file is Java's):
    /// StageDto.
    [[nodiscard]] static std::string stageOverride(std::string_view name);

    /// The save warning for a motor, of the code @p code in the mount named @p mountName, that a
    /// simulation named @p simulationName files under @p element (Stage3Engines, Stage2Engines or
    /// Stage1Engines), the engines of a stage of the file that does not hold the mount: "The
    /// motor <code> of '<mount>' in the simulation '<simulation>' is filed under <element>, a
    /// RockSim stage that does not hold its mount." The fourth defect named above this class
    /// (kept as Java files the engines, with the warning): SimulationResultsDto.
    [[nodiscard]] static std::string motorMisfiled(std::string_view code,
                                                   std::string_view mountName,
                                                   std::string_view simulationName,
                                                   std::string_view element);

    /// The save warning for a motor, of the code @p code in the mount named @p mountName, that a
    /// simulation named @p simulationName has and the file's record of it lacks, for the reason
    /// @p reason (kMotorNeverIgnites, kMotorMountNotInFile or kMotorStageBeyondThird): "The motor
    /// <code> of '<mount>' in the simulation '<simulation>' was left out of the RockSim file:
    /// <reason>." The fifth defect named above this class (fixed by the warning; the file is
    /// Java's): SimulationResultsDto.
    [[nodiscard]] static std::string motorLeftOut(std::string_view code, std::string_view mountName,
                                                  std::string_view simulationName,
                                                  std::string_view reason);

private:
    /// The id of the source of the component @p componentId: what registerSplitComponentTree()
    /// filed for it, or the id itself (Java: resolveSourceComponentId()).
    [[nodiscard]] Uuid resolveSourceComponentId(const Uuid& componentId) const;

    std::map<Uuid, Uuid>             m_sourceComponentIds;
    std::map<Uuid, std::vector<int>> m_motorMountSerialNumbers;
    std::map<Uuid, std::vector<int>> m_recoveryDeviceSerialNumbers;
    int                              m_nextSerialNumber{1};
    WarningSet                       m_warnings;
};

}  // namespace QtRocket

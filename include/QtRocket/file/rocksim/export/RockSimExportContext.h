#pragma once

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket
{

class RocketComponent;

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
/// - The kinds the export cannot write yet (reportUnported(), firstUnported()): while the export
///   is being built part by part, a branch of OpenRocket's that is not ported reports the Java
///   class it stands for, and RockSimSaver::marshalToRockSim() then fails with
///   ErrorCode::UNSUPPORTED_FORMAT and unportedKind() of the first kind reported, rather than
///   write a file that silently lacks the parts.
class RockSimExportContext final
{
public:
    /// The save warning for an export in which a number is NaN or an infinity (RockSimXmlWriter::
    /// wroteNonFinite()).
    static constexpr std::string_view kNonFiniteNumbers =
        "The RockSim file holds numbers that are not finite (NaN, INF or -INF); RockSim and "
        "QtRocket may not open it.";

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

    // ---- the kinds that are not ported yet

    /// Reports that the export met something of the kind @p kind (the name of the Java class
    /// OpenRocket's branch tests for: "LaunchLug", "PodSet", "Simulation") that it cannot write
    /// yet. The first kind reported is kept.
    void reportUnported(std::string_view kind);

    /// The first kind reportUnported() was given, or nullopt when the export met none.
    [[nodiscard]] const std::optional<std::string>& firstUnported() const noexcept
    {
        return m_firstUnported;
    }

    /// The message of an export that fails for a kind that is not ported: "QtRocket cannot export
    /// a <kind> to the RockSim format yet."
    [[nodiscard]] static std::string unportedKind(std::string_view kind);

private:
    /// The id of the source of the component @p componentId: what registerSplitComponentTree()
    /// filed for it, or the id itself (Java: resolveSourceComponentId()).
    [[nodiscard]] Uuid resolveSourceComponentId(const Uuid& componentId) const;

    std::map<Uuid, Uuid>             m_sourceComponentIds;
    std::map<Uuid, std::vector<int>> m_motorMountSerialNumbers;
    std::map<Uuid, std::vector<int>> m_recoveryDeviceSerialNumbers;
    int                              m_nextSerialNumber{1};
    WarningSet                       m_warnings;
    std::optional<std::string>       m_firstUnported;
};

}  // namespace QtRocket

#include "QtRocket/file/rocksim/export/RockSimExportContext.h"

#include <algorithm>
#include <cstddef>
#include <format>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "QtRocket/rocket/MassObject.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket
{

namespace
{

/// The serial numbers filed under @p id in @p serialNumbers, or none (Java: an immutable copy of
/// the list, or Collections.emptyList()).
[[nodiscard]] std::vector<int> serialNumbersOf(
    const std::map<Uuid, std::vector<int>>& serialNumbers, const Uuid& id)
{
    const auto found = serialNumbers.find(id);
    if (found == serialNumbers.end())
    {
        return {};
    }
    return found->second;
}

}  // namespace

void RockSimExportContext::registerMotorMount(const Uuid& mountId, int serialNumber)
{
    const Uuid sourceId = resolveSourceComponentId(mountId);
    m_motorMountSerialNumbers[sourceId].push_back(serialNumber);
}

std::vector<int> RockSimExportContext::getMotorMountSerialNumbers(const Uuid& mountId) const
{
    return serialNumbersOf(m_motorMountSerialNumbers, mountId);
}

void RockSimExportContext::registerRecoveryDevice(const Uuid& componentId, int serialNumber)
{
    const Uuid sourceId = resolveSourceComponentId(componentId);
    m_recoveryDeviceSerialNumbers[sourceId].push_back(serialNumber);
}

std::vector<int> RockSimExportContext::getRecoveryDeviceSerialNumbers(const Uuid& componentId) const
{
    return serialNumbersOf(m_recoveryDeviceSerialNumbers, componentId);
}

void RockSimExportContext::registerSplitComponentTree(const RocketComponent& source,
                                                      const RocketComponent& copy)
{
    m_sourceComponentIds.insert_or_assign(copy.getId(), resolveSourceComponentId(source.getId()));

    const std::size_t childCount = std::min(source.getChildCount(), copy.getChildCount());
    for (std::size_t i = 0; i < childCount; ++i)
    {
        registerSplitComponentTree(source.getChild(i), copy.getChild(i));
    }
}

Uuid RockSimExportContext::resolveSourceComponentId(const Uuid& componentId) const
{
    const auto found = m_sourceComponentIds.find(componentId);
    return found == m_sourceComponentIds.end() ? componentId : found->second;
}

std::string RockSimExportContext::stageLeftOut(std::string_view name)
{
    return std::format(
        "The stage '{}' was left out of the RockSim file: the format holds three stages.", name);
}

std::string RockSimExportContext::componentLeftOut(std::string_view name)
{
    return std::format(
        "The component '{}' was left out of the RockSim file: the format has no place for it "
        "there.",
        name);
}

std::string RockSimExportContext::subcomponentOverride(std::string_view name)
{
    return std::format(
        "The override of '{}' covers its subcomponents, which the RockSim file "
        "cannot say: they are exported with their own masses.",
        name);
}

std::string RockSimExportContext::launchLugInstances(std::string_view name, int count)
{
    return std::format("The launch lug '{}' has {} instances; the RockSim file holds one.", name,
                       count);
}

void RockSimExportContext::warnOfSubcomponentOverride(const RocketComponent& component)
{
    // The components inside a mass component are left out of the file (MassObjectDto names each
    // of them): they are not "exported with their own masses", and the file is right about the
    // mass the override stands for.
    if (component.getChildCount() == 0 || dynamic_cast<const MassObject*>(&component) != nullptr)
    {
        return;
    }
    // clang-format off
    // OpenRocket bug (to be numbered): An override that covers subcomponents is lost in the export
    // clang-format on
    // Fixed by the warning: the file holds the component's override and its subcomponents' own
    // masses, as Java writes them.
    const bool massCovers =
        component.isMassOverridden() && component.isSubcomponentsOverriddenMass();
    const bool cgCovers = component.isCGOverridden() && component.isSubcomponentsOverriddenCG();
    if (massCovers || cgCovers)
    {
        m_warnings.add(subcomponentOverride(component.getName()));
    }
}

std::string RockSimExportContext::rocketOverride(std::string_view name)
{
    return std::format(
        "The mass override of the rocket '{}' was left out of the RockSim file: the format has no "
        "place for it.",
        name);
}

std::string RockSimExportContext::stageOverride(std::string_view name)
{
    return std::format(
        "The override of the stage '{}' does not cover its subcomponents; the RockSim file holds "
        "it as that of the whole stage.",
        name);
}

std::string RockSimExportContext::motorMisfiled(std::string_view code, std::string_view mountName,
                                                std::string_view simulationName,
                                                std::string_view element)
{
    return std::format(
        "The motor {} of '{}' in the simulation '{}' is filed under {}, a RockSim stage that does "
        "not hold its mount.",
        code, mountName, simulationName, element);
}

std::string RockSimExportContext::motorLeftOut(std::string_view code, std::string_view mountName,
                                               std::string_view simulationName,
                                               std::string_view reason)
{
    return std::format(
        "The motor {} of '{}' in the simulation '{}' was left out of the RockSim file: {}.", code,
        mountName, simulationName, reason);
}

}  // namespace QtRocket

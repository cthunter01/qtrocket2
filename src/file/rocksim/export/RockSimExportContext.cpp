#include "QtRocket/file/rocksim/export/RockSimExportContext.h"

#include <algorithm>
#include <cstddef>
#include <format>
#include <map>
#include <string>
#include <string_view>
#include <vector>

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

void RockSimExportContext::reportUnported(std::string_view kind)
{
    if (!m_firstUnported.has_value())
    {
        m_firstUnported.emplace(kind);
    }
}

std::string RockSimExportContext::unportedKind(std::string_view kind)
{
    return std::format("QtRocket cannot export a {} to the RockSim format yet.", kind);
}

}  // namespace QtRocket

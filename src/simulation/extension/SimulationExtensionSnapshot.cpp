#include "QtRocket/simulation/extension/SimulationExtensionSnapshot.h"

#include <cstddef>
#include <memory>
#include <optional>
#include <vector>

#include "QtRocket/simulation/extension/SimulationExtension.h"

namespace QtRocket
{

namespace
{

/// Whether @p entry records @p extension (Java: the id compared with Objects.equals(), then
/// configEqual()).
[[nodiscard]] bool entryMatches(const std::optional<SimulationExtensionSnapshot::Entry>& entry,
                                const SimulationExtension*                               extension)
{
    if (!entry.has_value() || extension == nullptr)
    {
        return !entry.has_value() && extension == nullptr;
    }
    return entry->id == extension->getId() && entry->config.sameEntries(extension->getConfig());
}

/// Whether @p a and @p b record the same extension.
[[nodiscard]] bool sameEntry(const std::optional<SimulationExtensionSnapshot::Entry>& a,
                             const std::optional<SimulationExtensionSnapshot::Entry>& b)
{
    if (!a.has_value() || !b.has_value())
    {
        return a.has_value() == b.has_value();
    }
    return a->id == b->id && a->config.sameEntries(b->config);
}

}  // namespace

SimulationExtensionSnapshot::SimulationExtensionSnapshot(
    const std::vector<std::shared_ptr<SimulationExtension>>& extensions)
{
    m_entries.reserve(extensions.size());
    for (const std::shared_ptr<SimulationExtension>& extension : extensions)
    {
        if (extension == nullptr)
        {
            m_entries.emplace_back(std::nullopt);
        }
        else
        {
            m_entries.emplace_back(
                Entry{.id = extension->getId(), .config = extension->getConfig()});
        }
    }
}

bool SimulationExtensionSnapshot::matches(
    const std::vector<std::shared_ptr<SimulationExtension>>& extensions) const
{
    if (extensions.size() != m_entries.size())
    {
        return false;
    }
    for (std::size_t i = 0; i < m_entries.size(); ++i)
    {
        if (!entryMatches(m_entries[i], extensions[i].get()))
        {
            return false;
        }
    }
    return true;
}

bool SimulationExtensionSnapshot::operator==(const SimulationExtensionSnapshot& other) const
{
    if (other.m_entries.size() != m_entries.size())
    {
        return false;
    }
    for (std::size_t i = 0; i < m_entries.size(); ++i)
    {
        if (!sameEntry(m_entries[i], other.m_entries[i]))
        {
            return false;
        }
    }
    return true;
}

}  // namespace QtRocket

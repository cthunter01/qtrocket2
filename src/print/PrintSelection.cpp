#include "QtRocket/print/PrintSelection.h"

#include <optional>
#include <set>
#include <vector>

#include "QtRocket/print/PrintableKind.h"

namespace QtRocket
{

void PrintSelection::add(std::optional<int> stageNumber, PrintableKind kind)
{
    // previous.computeIfAbsent(printable, k -> new TreeSet<>()), then the stage when not null
    std::set<int>& stages = m_stages[kind];
    if (stageNumber.has_value())
    {
        stages.insert(*stageNumber);
    }
}

bool PrintSelection::contains(PrintableKind kind) const
{
    return m_stages.contains(kind);
}

std::optional<std::set<int>> PrintSelection::stagesOf(PrintableKind kind) const
{
    const auto found = m_stages.find(kind);
    if (found == m_stages.end())
    {
        return std::nullopt;
    }
    return found->second;
}

std::vector<PrintSelection::Entry> PrintSelection::entries() const
{
    std::vector<Entry> result;
    result.reserve(m_stages.size());
    for (const auto& [kind, stages] : m_stages)
    {
        result.push_back(Entry{.kind = kind, .stages = stages});
    }
    return result;
}

}  // namespace QtRocket

#pragma once

#include <map>
#include <optional>
#include <set>
#include <vector>

#include "QtRocket/print/PrintableKind.h"

namespace QtRocket
{

/// What the user chose to print (OpenRocket's Swing gui/print/PrintableContext as the print
/// dialog fills it, RocketPrintTree.getToBePrinted()): each chosen kind with the stage numbers it
/// is printed for. Only the stage specific kinds (isStageSpecific(): the parts detail and the
/// fin templates) use their stages; a fin template is printed for a fin set whose stage number
/// is among them, and for none when the set is empty (AbstractPrintStrategy.shouldPrintStage()).
///
/// Java's class is both the map and the entries its iterator hands out (a printable with its
/// stage set; compareTo() by print order); here the map is this class and entries() gives the
/// entries, in the kinds' declaration order (Java's TreeMap keyed by the enum), which is the
/// order PrintController writes them in.
class PrintSelection
{
public:
    /// One chosen kind and its stage numbers, ascending (Java's TreeSet).
    struct Entry
    {
        PrintableKind kind{PrintableKind::DESIGN_REPORT};
        std::set<int> stages;

        [[nodiscard]] bool operator==(const Entry&) const = default;
    };

    /// add(stageNumber, printable): chooses @p kind (with no stage yet when it is new) and adds
    /// @p stageNumber to its stages when given (Java's null adds none).
    void add(std::optional<int> stageNumber, PrintableKind kind);

    /// True when @p kind was chosen.
    [[nodiscard]] bool contains(PrintableKind kind) const;

    /// The stages of @p kind, or nullopt when it was not chosen.
    [[nodiscard]] std::optional<std::set<int>> stagesOf(PrintableKind kind) const;

    /// Every chosen kind with its stages, in declaration order (Java's iterator()).
    [[nodiscard]] std::vector<Entry> entries() const;

    /// True when nothing was chosen.
    [[nodiscard]] bool empty() const noexcept { return m_stages.empty(); }

    [[nodiscard]] bool operator==(const PrintSelection&) const = default;

private:
    std::map<PrintableKind, std::set<int>> m_stages;
};

}  // namespace QtRocket

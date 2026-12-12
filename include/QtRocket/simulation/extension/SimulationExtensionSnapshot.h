#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "QtRocket/util/Config.h"

namespace QtRocket
{

class SimulationExtension;

/// What a list of simulation extensions was at one moment: each extension's id and a copy of its
/// configuration, in the list's order. An addition: OpenRocket's Simulation keeps no such record
/// (OpenRocket bug 136: the extensions a simulation ran with are not part of its status, so
/// adding, copying, configuring or deleting an extension leaves stale data "Up to date"), but its
/// Monte Carlo cache keeps the same pairs (swing's LandingDispersionAnalysisCache.java:115-204,
/// SimulationInputState's list of ExtensionState) to tell whether a result still belongs to a
/// simulation's inputs.
///
/// Simulation keeps one with the record of a run (Simulation::getSimulatedExtensions()), and
/// getStatus() finds the data OUTDATED when the extensions no longer match it; the Monte Carlo
/// cache of a window reuses it the way OpenRocket's cache uses its ExtensionState.
///
/// Comparison, as OpenRocket compares two lists of extensions (document/Simulation.java:927-956's
/// simulationExtensionsEqual() and :1012-1028's configEqual(), and the cache's
/// ExtensionState.matches()): the same number of extensions, and pairwise the same id and the
/// same configuration entries (Config::sameEntries(): the same keys, in whatever order they
/// were put, with equal values of the same Java type, so the Integer 5 does not match the
/// Double 5.0). Identity does not count: a clone of an extension matches the snapshot of the
/// original as long as neither was configured since. A null extension is recorded as null and
/// matches only a null extension (Java's simulationExtensionsEqual(): extA == extB; its cache
/// would throw a NullPointerException there).
///
/// A value: copying it copies the entries; it refers to no extension, so it may be read on any
/// thread and outlive the extensions it was taken of.
class SimulationExtensionSnapshot
{
public:
    /// One extension of the list: its id and its configuration.
    struct Entry
    {
        std::string id;
        Config      config;
    };

    /// The snapshot of an empty list.
    SimulationExtensionSnapshot() = default;

    /// The snapshot of @p extensions as they are now: SimulationExtension::getId() and
    /// getConfig() of each, in order, a null extension as nullopt.
    explicit SimulationExtensionSnapshot(
        const std::vector<std::shared_ptr<SimulationExtension>>& extensions);

    /// The number of extensions recorded.
    [[nodiscard]] std::size_t size() const noexcept { return m_entries.size(); }

    /// Whether no extension is recorded.
    [[nodiscard]] bool empty() const noexcept { return m_entries.empty(); }

    /// The entries, in the list's order; nullopt for a null extension.
    [[nodiscard]] const std::vector<std::optional<Entry>>& entries() const noexcept
    {
        return m_entries;
    }

    /// Whether @p extensions, as they are now, are the extensions recorded (see the class
    /// comment, "Comparison").
    [[nodiscard]] bool matches(
        const std::vector<std::shared_ptr<SimulationExtension>>& extensions) const;

    /// Whether @p other records the same extensions: the comparison of matches(), entry by entry.
    [[nodiscard]] bool operator==(const SimulationExtensionSnapshot& other) const;

private:
    std::vector<std::optional<Entry>> m_entries;
};

}  // namespace QtRocket

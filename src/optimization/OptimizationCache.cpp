#include "QtRocket/optimization/OptimizationCache.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <vector>

#include "QtRocket/optimization/OptimizationEvaluation.h"
#include "QtRocket/optimization/OptimizationPoint.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket
{

namespace
{

constexpr std::size_t kNotFound = std::numeric_limits<std::size_t>::max();

}  // namespace

bool OptimizationCache::isOutsideRange(const OptimizationPoint& point) noexcept
{
    // Java: !(d >= 0.0 && d <= 1.0), which includes NaN in the disallowed range.
    return std::ranges::any_of(point.coordinates(),
                               [](double d) { return std::isnan(d) || d < 0.0 || d > 1.0; });
}

void OptimizationCache::compute(const OptimizationPoint& point)
{
    if (isOutsideRange(point))
    {
        return;
    }
    const std::int32_t hash = point.hashCode();
    if (findValueEntry(point, hash) != nullptr || findQueued(point, hash) != nullptr)
    {
        // Evaluated already, or being evaluated.
        return;
    }
    m_queue.push_back(QueuedEntry{.id = m_nextId++, .point = point, .hash = hash, .value = {}});
}

void OptimizationCache::compute(std::span<const OptimizationPoint> points)
{
    for (const OptimizationPoint& point : points)
    {
        compute(point);
    }
}

bool OptimizationCache::waitFor(std::span<const OptimizationPoint> points)
{
    m_needed.clear();
    m_waitedFor.assign(points.begin(), points.end());
    bool blocked = false;
    for (const OptimizationPoint& point : points)
    {
        if (isOutsideRange(point))
        {
            continue;
        }
        const std::int32_t hash = point.hashCode();
        if (findValueEntry(point, hash) != nullptr)
        {
            continue;
        }
        const QueuedEntry* queued = findQueued(point, hash);
        if (queued == nullptr)
        {
            if (blocked)
            {
                // Java looks this point up only after the earlier waits, whose values may match it.
                continue;
            }
            bug("waitFor called for " + point.toString() + " but it is not being computed");
        }
        if (queued->value.has_value())
        {
            if (!blocked)
            {
                storeValue(point, hash, *queued->value);
            }
            continue;
        }
        blocked = true;
        if (!isNeeded(queued->id))
        {
            m_needed.push_back(queued->id);
        }
    }
    // The ids grow in queue order: Java's single executor thread evaluates in that order.
    std::ranges::sort(m_needed);
    if (!blocked)
    {
        m_waitedFor.clear();
    }
    return !blocked;
}

bool OptimizationCache::abort(const OptimizationPoint& point)
{
    if (isOutsideRange(point))
    {
        return false;
    }
    const std::int32_t hash = point.hashCode();
    if (findValueEntry(point, hash) != nullptr)
    {
        return true;
    }
    const std::size_t index = queuedIndex(point, hash);
    if (index == kNotFound)
    {
        bug("abort called for " + point.toString() + " but it is not being computed");
    }
    const auto queued = m_queue.begin() + static_cast<std::ptrdiff_t>(index);
    QTROCKET_ASSERT(!isNeeded(queued->id));
    const std::optional<double> value = queued->value;
    m_queue.erase(queued);
    if (value.has_value())
    {
        // Evaluated already: Java stores the result anyway.
        storeValue(point, hash, *value);
        return true;
    }
    return false;
}

double OptimizationCache::getValue(const OptimizationPoint& point) const
{
    const std::optional<double> value = findValue(point);
    if (!value.has_value())
    {
        bug(point.toString() + " is not in function cache.");
    }
    return *value;
}

std::optional<double> OptimizationCache::findValue(const OptimizationPoint& point) const
{
    if (isOutsideRange(point))
    {
        return std::numeric_limits<double>::max();
    }
    const ValueEntry* entry = findValueEntry(point, point.hashCode());
    if (entry == nullptr)
    {
        return std::nullopt;
    }
    return entry->value;
}

std::vector<OptimizationPoint> OptimizationCache::neededPoints() const
{
    std::vector<OptimizationPoint> points;
    points.reserve(m_needed.size());
    for (const QueuedEntry& queued : m_queue)
    {
        if (isNeeded(queued.id))
        {
            points.push_back(queued.point);
        }
    }
    return points;
}

void OptimizationCache::setValue(const OptimizationPoint& point, double value)
{
    for (QueuedEntry& queued : m_queue)
    {
        if (isNeeded(queued.id) && queued.point.coordinates() == point.coordinates())
        {
            queued.value = value;
            std::erase(m_needed, queued.id);
            m_evaluations.push_back(OptimizationEvaluation{.point = queued.point, .value = value});
            return;
        }
    }
    bug("a value for " + point.toString() + ", which the optimizer does not wait for");
}

void OptimizationCache::stopWaiting()
{
    for (const OptimizationPoint& point : m_waitedFor)
    {
        if (isOutsideRange(point))
        {
            continue;
        }
        const std::int32_t hash = point.hashCode();
        if (findValueEntry(point, hash) != nullptr)
        {
            continue;
        }
        const QueuedEntry* queued = findQueued(point, hash);
        if (queued == nullptr || !queued->value.has_value())
        {
            // Java's wait was interrupted here: the later points were never stored.
            break;
        }
        storeValue(point, hash, *queued->value);
    }
    m_waitedFor.clear();
    m_needed.clear();
}

std::vector<OptimizationPoint> OptimizationCache::queuedPoints() const
{
    std::vector<OptimizationPoint> points;
    for (const QueuedEntry& queued : m_queue)
    {
        if (!queued.value.has_value())
        {
            points.push_back(queued.point);
        }
    }
    return points;
}

const OptimizationCache::ValueEntry* OptimizationCache::findValueEntry(
    const OptimizationPoint& point, std::int32_t hash) const
{
    const auto bucket = m_valuesByHash.find(hash);
    if (bucket == m_valuesByHash.end())
    {
        return nullptr;
    }
    for (const std::size_t index : bucket->second)
    {
        // Java's HashMap: the looked-up key's equals() with the stored key.
        if (point.equals(m_values[index].point))
        {
            return &m_values[index];
        }
    }
    return nullptr;
}

const OptimizationCache::QueuedEntry* OptimizationCache::findQueued(const OptimizationPoint& point,
                                                                    std::int32_t hash) const
{
    const std::size_t index = queuedIndex(point, hash);
    return index == kNotFound ? nullptr : &m_queue[index];
}

std::size_t OptimizationCache::queuedIndex(const OptimizationPoint& point, std::int32_t hash) const
{
    for (std::size_t index = 0; index < m_queue.size(); ++index)
    {
        if (m_queue[index].hash == hash && point.equals(m_queue[index].point))
        {
            return index;
        }
    }
    return kNotFound;
}

void OptimizationCache::storeValue(const OptimizationPoint& point, std::int32_t hash, double value)
{
    m_valuesByHash[hash].push_back(m_values.size());
    m_values.push_back(ValueEntry{.point = point, .value = value});
}

bool OptimizationCache::isNeeded(std::uint64_t id) const noexcept
{
    return std::ranges::find(m_needed, id) != m_needed.end();
}

}  // namespace QtRocket

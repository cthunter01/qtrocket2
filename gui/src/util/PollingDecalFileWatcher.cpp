#include "QtRocket/gui/util/PollingDecalFileWatcher.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <filesystem>
#include <memory>
#include <optional>
#include <system_error>
#include <utility>
#include <vector>

#include <QObject>
#include <QString>
#include <QTimer>

#include "QtRocket/document/DecalImage.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

namespace
{

/// What the reports of a listener's failure name.
[[nodiscard]] QString context()
{
    return QStringLiteral("DecalFileWatcher");
}

}  // namespace

PollingDecalFileWatcher::PollingDecalFileWatcher(std::chrono::milliseconds interval)
{
    if (interval.count() < 0)
    {
        bug("The decal file watcher's interval must not be negative");
    }
    m_timer.setInterval(interval);
    QObject::connect(&m_timer, &QTimer::timeout, &m_timer,
                     guarded([this] { static_cast<void>(poll()); }, context()));
}

PollingDecalFileWatcher::~PollingDecalFileWatcher() = default;

void PollingDecalFileWatcher::watch(const std::shared_ptr<const DecalImage>& image,
                                    const std::filesystem::path&             file)
{
    QTROCKET_ASSERT(image != nullptr);
    cancel(*image);
    m_watches.push_back({.image = image, .file = file, .lastModified = modificationTime(file)});
    if (!m_timer.isActive())
    {
        m_timer.start();
    }
}

void PollingDecalFileWatcher::cancel(const DecalImage& image)
{
    std::erase_if(m_watches, [&image](const Watch& watch) {
        const std::shared_ptr<const DecalImage> live = watch.image.lock();
        return live == nullptr || live.get() == &image;
    });
    if (m_watches.empty())
    {
        m_timer.stop();
    }
}

bool PollingDecalFileWatcher::isWatched(const DecalImage& image) const
{
    return std::ranges::any_of(
        m_watches, [&image](const Watch& watch) { return watch.image.lock().get() == &image; });
}

std::size_t PollingDecalFileWatcher::poll()
{
    dropEnded();
    // Every file is read before a listener runs: a listener may watch, cancel or destroy images.
    std::vector<std::shared_ptr<const DecalImage>> changed;
    for (Watch& watch : m_watches)
    {
        std::shared_ptr<const DecalImage>                    image = watch.image.lock();
        const std::optional<std::filesystem::file_time_type> modified =
            modificationTime(watch.file);
        if (image == nullptr || !modified.has_value())
        {
            continue;
        }
        if (!watch.lastModified.has_value())
        {
            watch.lastModified = modified;
        }
        else if (*modified > *watch.lastModified)
        {
            watch.lastModified = modified;
            changed.push_back(std::move(image));
        }
    }
    for (const std::shared_ptr<const DecalImage>& image : changed)
    {
        static_cast<void>(Guard::run([&image] { image->fireChangeEvent(); }, context()));
    }
    dropEnded();
    return changed.size();
}

std::optional<std::filesystem::path> PollingDecalFileWatcher::watchedFile(
    const DecalImage& image) const
{
    for (const Watch& watch : m_watches)
    {
        if (watch.image.lock().get() == &image)
        {
            return watch.file;
        }
    }
    return std::nullopt;
}

std::size_t PollingDecalFileWatcher::watchCount() const
{
    return static_cast<std::size_t>(std::ranges::count_if(
        m_watches, [](const Watch& watch) { return !watch.image.expired(); }));
}

std::optional<std::filesystem::file_time_type> PollingDecalFileWatcher::modificationTime(
    const std::filesystem::path& file)
{
    std::error_code                       error;
    const std::filesystem::file_time_type time = std::filesystem::last_write_time(file, error);
    if (error)
    {
        return std::nullopt;
    }
    return time;
}

void PollingDecalFileWatcher::dropEnded()
{
    std::erase_if(m_watches, [](const Watch& watch) { return watch.image.expired(); });
    if (m_watches.empty())
    {
        m_timer.stop();
    }
}

}  // namespace QtRocket::Gui

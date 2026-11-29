#pragma once

#include <chrono>
#include <cstddef>
#include <filesystem>
#include <memory>
#include <optional>
#include <vector>

#include <QTimer>

#include "QtRocket/gui/util/DecalFileWatcher.h"

namespace QtRocket
{
class DecalImage;
}  // namespace QtRocket

namespace QtRocket::Gui
{

/// The application's DecalFileWatcher (the orchestrator's decision O-M5-4; OpenRocket's
/// WatchServiceImpl with a FileWatcher per edit, swing gui/watcher/): a QTimer of the GUI thread
/// polls the watched files every interval() (DecalFileWatcher::kPollIntervalMilliseconds, Java's
/// INTERVAL_MS) while one is watched, and not at all when none is. For each watch it compares the
/// file's last modification time (std::filesystem::last_write_time()) with the latest one it has
/// seen (FileWatcher.monitor()):
/// - watch() reads it at once, as Java's first poll runs at once (scheduleWithFixedDelay() with no
///   initial delay): the time the decal editor's export gave the file;
/// - a later time fires the image's change event (DecalImage::fireChangeEvent(), FileWatcher.
///   handleEvent()) and becomes the latest; an equal or an earlier one fires nothing;
/// - a file that does not exist, or whose time cannot be read, fires nothing and leaves the
///   latest time as it was; when no time was seen yet, the first one seen fires nothing either
///   (Java's lastModified() of 0).
/// Each image is held weakly: an image destroyed (its design closed) ends its watch at the next
/// poll, and isWatched() never names one. The events fire through Guard (what a listener throws
/// is reported, and the poll goes on with the next watch), after the poll has read every file, in
/// the order of the watches; a listener may watch, cancel or destroy images meanwhile. Nothing
/// runs on another thread (Java's WatchService polls on two threads of its own and fires there).
/// No QFileSystemWatcher, which is unreliable on CI's file systems.
///
/// Deviations from OpenRocket: a watch of an image replaces its earlier one (DecalFileWatcher),
/// and a watch ends with its image; Java polls every file for the life of the process.
///
/// GUI thread only. Not copyable or movable (DecalFileWatcher).
class PollingDecalFileWatcher final : public DecalFileWatcher
{
public:
    /// The time between two polls of the application's watcher.
    static constexpr std::chrono::milliseconds kPollInterval{kPollIntervalMilliseconds};

    /// A watcher that polls every @p interval (kPollInterval, or a test's).
    /// @throws BugError when @p interval is negative
    explicit PollingDecalFileWatcher(std::chrono::milliseconds interval = kPollInterval);
    ~PollingDecalFileWatcher() override;
    PollingDecalFileWatcher(const PollingDecalFileWatcher&)            = delete;
    PollingDecalFileWatcher& operator=(const PollingDecalFileWatcher&) = delete;
    PollingDecalFileWatcher(PollingDecalFileWatcher&&)                 = delete;
    PollingDecalFileWatcher& operator=(PollingDecalFileWatcher&&)      = delete;

    /// Watches @p file for @p image (not null) in place of the image's earlier watch, reading the
    /// file's time now, and starts the timer when it is not running.
    /// @throws BugError when @p image is null
    void watch(const std::shared_ptr<const DecalImage>& image,
               const std::filesystem::path&             file) override;
    /// Ends the watch of @p image (and of every image destroyed); the timer stops when no watch is
    /// left.
    void               cancel(const DecalImage& image) override;
    [[nodiscard]] bool isWatched(const DecalImage& image) const override;

    /// One poll, as the timer's (see the class comment): how many change events it fired. The
    /// timer stops when no watch is left.
    std::size_t poll();

    /// The file watched for @p image, or nullopt when it is not watched.
    [[nodiscard]] std::optional<std::filesystem::path> watchedFile(const DecalImage& image) const;
    /// The number of the watches whose image is alive.
    [[nodiscard]] std::size_t watchCount() const;
    /// The time between two polls.
    [[nodiscard]] std::chrono::milliseconds interval() const noexcept
    {
        return m_timer.intervalAsDuration();
    }
    /// Whether the timer runs (a watch was made and not every watch has ended since).
    [[nodiscard]] bool isPolling() const noexcept { return m_timer.isActive(); }

private:
    /// A watch: the image weakly, its file and the latest modification time seen (none yet).
    struct Watch
    {
        std::weak_ptr<const DecalImage>                image;
        std::filesystem::path                          file;
        std::optional<std::filesystem::file_time_type> lastModified;
    };

    /// The modification time of @p file, or nullopt when it does not exist or cannot be read.
    [[nodiscard]] static std::optional<std::filesystem::file_time_type> modificationTime(
        const std::filesystem::path& file);
    /// Drops the watches of the images destroyed, and stops the timer when none is left.
    void dropEnded();

    std::vector<Watch> m_watches;
    QTimer             m_timer;
};

}  // namespace QtRocket::Gui

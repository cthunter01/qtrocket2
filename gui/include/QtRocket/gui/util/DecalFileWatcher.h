#pragma once

#include <filesystem>
#include <memory>

namespace QtRocket
{
class DecalImage;
}  // namespace QtRocket

namespace QtRocket::Gui
{

/// Watches the files that decal images are edited in (OpenRocket's WatchService with a
/// FileWatcher per edit, EditDecalHelper.launchEditor()): when the decal editor (util/DecalEditor)
/// has written an image to a file, given the image that file (DecalImage::setDecalFile()) and
/// started the user's editor on it, it watches the file, and every change the editor saves fires
/// the image's change event (DecalImage::fireChangeEvent(), FileWatcher.handleEvent()), so that
/// what shows the image reads it anew.
///
/// The application's watcher (run 2's util/PollingDecalFileWatcher, O-M5-4) polls on the GUI
/// thread with a QTimer every kPollIntervalMilliseconds, as Java's WatchServiceImpl schedules its
/// FileWatchers: the first poll of a file reads its modification time, and each later poll that
/// finds a later one fires (FileWatcher.monitor()); a file that does not exist fires nothing. It
/// fires through Guard (what a listener throws is reported, the poll goes on), and holds each
/// image weakly: an image destroyed (its design closed) ends its watch. No QFileSystemWatcher,
/// which is unreliable on CI's file systems. The tests' (tests/gui/ManualDecalFileWatcher.h, in
/// TestGuiServices) records the watches and fires one when the test says.
///
/// Deviation: a new watch of an image replaces its earlier one (a decal edited again is watched
/// in its new file only), where Java's earlier FileWatcher polls on for the life of the process.
class DecalFileWatcher
{
public:
    /// WatchServiceImpl.INTERVAL_MS: the time between two polls of the application's watcher.
    static constexpr int kPollIntervalMilliseconds = 1000;

    DecalFileWatcher()                                   = default;
    virtual ~DecalFileWatcher()                          = default;
    DecalFileWatcher(const DecalFileWatcher&)            = delete;
    DecalFileWatcher& operator=(const DecalFileWatcher&) = delete;
    DecalFileWatcher(DecalFileWatcher&&)                 = delete;
    DecalFileWatcher& operator=(DecalFileWatcher&&)      = delete;

    /// Watches @p file for @p image (not null) from now on, held weakly, in place of the image's
    /// earlier watch: a change of the file fires the image's change event.
    virtual void watch(const std::shared_ptr<const DecalImage>& image,
                       const std::filesystem::path&             file) = 0;

    /// Ends the watch of @p image, if it has one.
    virtual void cancel(const DecalImage& image) = 0;

    /// Whether @p image is watched (an image destroyed is not).
    [[nodiscard]] virtual bool isWatched(const DecalImage& image) const = 0;
};

}  // namespace QtRocket::Gui

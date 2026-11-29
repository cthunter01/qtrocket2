// The application's decal file watcher (util/PollingDecalFileWatcher, the orchestrator's decision
// O-M5-4): a GUI-thread QTimer that compares each watched file's modification time with the latest
// one it has seen, as OpenRocket's FileWatcher.monitor() does (the probe
// tools/openrocket-probes/decal-editor, "== file watcher": missing, made, unchanged, later,
// earlier, gone, back), and fires the image's change event through Guard. The tests set the files'
// times themselves and poll by hand (poll()), or let a timer of no interval run in the event loop:
// no sleep, no wait for the clock.

#include "QtRocket/gui/util/PollingDecalFileWatcher.h"

#include <chrono>
#include <filesystem>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>

#include <QCoreApplication>
#include <QString>
#include <QTest>
#include <QtCore/qtestsupport_core.h>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/document/DecalImage.h"
#include "QtRocket/gui/util/DecalFileWatcher.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/FileIo.h"
#include "QtRocket/util/Signal.h"
#include "RecordingGuardHook.h"
#include "TestTempDir.h"
#include "document/TestAttachments.h"

namespace QtRocket::Gui
{

namespace
{

using PollingDecalFileWatcherTest = Gui::Test::GuiTest;
using std::chrono::seconds;

/// An image with bytes of its own, whose change events are counted.
class CountedImage
{
public:
    explicit CountedImage(const std::string& name)
      : m_image(std::make_shared<DecalImage>(
            std::make_shared<QtRocket::Test::MemoryAttachment>(name, "bytes of " + name))),
        m_connection(m_image->changed().connect([this] { ++m_changes; }))
    {
    }

    [[nodiscard]] const std::shared_ptr<DecalImage>& image() const noexcept { return m_image; }
    [[nodiscard]] int                                changes() const noexcept { return m_changes; }
    /// Destroys the image (its design closed).
    void destroy()
    {
        m_connection.disconnect();
        m_image.reset();
    }

private:
    std::shared_ptr<DecalImage> m_image;
    int                         m_changes{0};
    Signal<>::ScopedConnection  m_connection;
};

/// A file of @p directory named @p name with @p time as its modification time.
std::filesystem::path writeFileAt(const std::filesystem::path& directory, const std::string& name,
                                  std::filesystem::file_time_type time)
{
    const std::filesystem::path file = directory / name;
    EXPECT_TRUE(QtRocket::writeTextFile(file, "image").has_value());
    std::filesystem::last_write_time(file, time);
    return file;
}

/// A modification time long ago, so that the file system's own times never reach it: one time
/// for the whole process, read once, so that base() + 1 s is always earlier than base() + 2 s
/// (the clock read again between two calls could pass a second or step).
[[nodiscard]] std::filesystem::file_time_type base()
{
    static const std::filesystem::file_time_type kBase =
        std::filesystem::file_time_type::clock::now() - std::chrono::hours(24 * 365);
    return kBase;
}

TEST_F(PollingDecalFileWatcherTest, PollsEverySecondWhileAFileIsWatched)
{
    // WatchServiceImpl.INTERVAL_MS.
    const PollingDecalFileWatcher watcher;
    EXPECT_EQ(watcher.interval(), std::chrono::milliseconds(1000));
    EXPECT_EQ(PollingDecalFileWatcher::kPollInterval,
              std::chrono::milliseconds(DecalFileWatcher::kPollIntervalMilliseconds));
    EXPECT_FALSE(watcher.isPolling());
    EXPECT_THROW(PollingDecalFileWatcher(std::chrono::milliseconds(-1)), BugError);
}

TEST_F(PollingDecalFileWatcherTest, AFileFiresWhenItsTimeIsLaterThanTheLatestSeen)
{
    // The probe's "== file watcher": made (the first time seen fires nothing), unchanged, later,
    // unchanged, earlier, later, gone, back later.
    const QtRocket::Test::TempDir directory;
    const std::filesystem::path   file = directory.resolve("watched.png");
    const CountedImage            image("decals/a.png");
    PollingDecalFileWatcher       watcher;
    watcher.watch(image.image(), file);
    EXPECT_TRUE(watcher.isWatched(*image.image()));
    EXPECT_TRUE(watcher.isPolling());
    EXPECT_EQ(watcher.watchedFile(*image.image()), file);

    EXPECT_EQ(watcher.poll(), 0U);  // missing
    static_cast<void>(writeFileAt(directory.path(), "watched.png", base()));
    EXPECT_EQ(watcher.poll(), 0U);  // made
    EXPECT_EQ(watcher.poll(), 0U);  // unchanged
    std::filesystem::last_write_time(file, base() + seconds(2));
    EXPECT_EQ(watcher.poll(), 1U);  // later
    EXPECT_EQ(image.changes(), 1);
    EXPECT_EQ(watcher.poll(), 0U);  // unchanged
    std::filesystem::last_write_time(file, base() + seconds(1));
    EXPECT_EQ(watcher.poll(), 0U);  // earlier
    std::filesystem::last_write_time(file, base() + seconds(3));
    EXPECT_EQ(watcher.poll(), 1U);  // later
    std::filesystem::remove(file);
    EXPECT_EQ(watcher.poll(), 0U);  // gone
    static_cast<void>(writeFileAt(directory.path(), "watched.png", base() + seconds(4)));
    EXPECT_EQ(watcher.poll(), 1U);  // back, later
    EXPECT_EQ(image.changes(), 3);
    EXPECT_TRUE(watcher.isWatched(*image.image()));
}

TEST_F(PollingDecalFileWatcherTest, TheTimeOfTheExportIsReadWhenTheWatchIsMade)
{
    // Java's first poll runs at once: the time the decal editor's export gave the file is the
    // first one seen, and the editor's first save fires.
    const QtRocket::Test::TempDir directory;
    const std::filesystem::path   file = writeFileAt(directory.path(), "OR_graphics1.png", base());
    const CountedImage            image("decals/a.png");
    PollingDecalFileWatcher       watcher;
    watcher.watch(image.image(), file);
    std::filesystem::last_write_time(file, base() + seconds(1));
    EXPECT_EQ(watcher.poll(), 1U);
    EXPECT_EQ(image.changes(), 1);
}

TEST_F(PollingDecalFileWatcherTest, AWatchOfAnImageReplacesItsEarlierWatch)
{
    const QtRocket::Test::TempDir directory;
    const std::filesystem::path   first  = writeFileAt(directory.path(), "first.png", base());
    const std::filesystem::path   second = writeFileAt(directory.path(), "second.png", base());
    const CountedImage            image("decals/a.png");
    const CountedImage            other("decals/b.png");
    PollingDecalFileWatcher       watcher;
    watcher.watch(image.image(), first);
    watcher.watch(other.image(), first);
    watcher.watch(image.image(), second);
    EXPECT_EQ(watcher.watchCount(), 2U);
    EXPECT_EQ(watcher.watchedFile(*image.image()), second);
    // The first file changed: only the other image watches it now.
    std::filesystem::last_write_time(first, base() + seconds(1));
    EXPECT_EQ(watcher.poll(), 1U);
    EXPECT_EQ(image.changes(), 0);
    EXPECT_EQ(other.changes(), 1);
    std::filesystem::last_write_time(second, base() + seconds(1));
    EXPECT_EQ(watcher.poll(), 1U);
    EXPECT_EQ(image.changes(), 1);
}

TEST_F(PollingDecalFileWatcherTest, CancelEndsAWatchAndTheLastEndsThePolling)
{
    const QtRocket::Test::TempDir directory;
    const std::filesystem::path   file = writeFileAt(directory.path(), "watched.png", base());
    const CountedImage            image("decals/a.png");
    const CountedImage            other("decals/b.png");
    PollingDecalFileWatcher       watcher;
    watcher.watch(image.image(), file);
    watcher.watch(other.image(), file);
    watcher.cancel(*image.image());
    EXPECT_FALSE(watcher.isWatched(*image.image()));
    EXPECT_TRUE(watcher.isPolling());
    std::filesystem::last_write_time(file, base() + seconds(1));
    EXPECT_EQ(watcher.poll(), 1U);
    EXPECT_EQ(image.changes(), 0);
    watcher.cancel(*other.image());
    EXPECT_FALSE(watcher.isPolling());
    EXPECT_EQ(watcher.watchCount(), 0U);
    EXPECT_EQ(watcher.watchedFile(*other.image()), std::nullopt);
}

TEST_F(PollingDecalFileWatcherTest, ADestroyedImageEndsItsWatch)
{
    const QtRocket::Test::TempDir directory;
    const std::filesystem::path   file = writeFileAt(directory.path(), "watched.png", base());
    CountedImage                  image("decals/a.png");
    PollingDecalFileWatcher       watcher;
    watcher.watch(image.image(), file);
    image.destroy();
    EXPECT_EQ(watcher.watchCount(), 0U);
    std::filesystem::last_write_time(file, base() + seconds(1));
    EXPECT_EQ(watcher.poll(), 0U);
    // The poll dropped the watch and stopped the timer.
    EXPECT_FALSE(watcher.isPolling());
    // A new image (whatever its address) is not watched.
    const CountedImage again("decals/a.png");
    EXPECT_FALSE(watcher.isWatched(*again.image()));
}

TEST_F(PollingDecalFileWatcherTest, AListenerThatThrowsIsReportedAndThePollGoesOn)
{
    const QtRocket::Test::TempDir    directory;
    const std::filesystem::path      file = writeFileAt(directory.path(), "watched.png", base());
    const CountedImage               first("decals/a.png");
    const CountedImage               second("decals/b.png");
    const Signal<>::ScopedConnection thrower(
        first.image()->changed().connect([] { throw std::runtime_error("listener failed"); }));
    const Gui::Test::RecordingGuardHook reports;
    PollingDecalFileWatcher             watcher;
    watcher.watch(first.image(), file);
    watcher.watch(second.image(), file);
    std::filesystem::last_write_time(file, base() + seconds(1));
    EXPECT_EQ(watcher.poll(), 2U);
    EXPECT_EQ(second.changes(), 1);
    ASSERT_EQ(reports.failures().size(), 1U);
    EXPECT_EQ(reports.failures().front().context, QStringLiteral("DecalFileWatcher"));
}

TEST_F(PollingDecalFileWatcherTest, AListenerMayWatchAndCancelWhileThePollFires)
{
    const QtRocket::Test::TempDir    directory;
    const std::filesystem::path      file  = writeFileAt(directory.path(), "watched.png", base());
    const std::filesystem::path      other = writeFileAt(directory.path(), "other.png", base());
    CountedImage                     first("decals/a.png");
    CountedImage                     second("decals/b.png");
    PollingDecalFileWatcher          watcher;
    const Signal<>::ScopedConnection rewatch(
        first.image()->changed().connect([&watcher, &first, &second, &other] {
            watcher.cancel(*second.image());
            watcher.watch(first.image(), other);
        }));
    watcher.watch(first.image(), file);
    watcher.watch(second.image(), file);
    std::filesystem::last_write_time(file, base() + seconds(1));
    // Both changed before a listener ran: both fire.
    EXPECT_EQ(watcher.poll(), 2U);
    EXPECT_EQ(watcher.watchedFile(*first.image()), other);
    EXPECT_FALSE(watcher.isWatched(*second.image()));
}

TEST_F(PollingDecalFileWatcherTest, TheTimerPollsInTheEventLoop)
{
    // A watcher of no interval polls in every turn of the event loop.
    const QtRocket::Test::TempDir directory;
    const std::filesystem::path   file = writeFileAt(directory.path(), "watched.png", base());
    CountedImage                  image("decals/a.png");
    PollingDecalFileWatcher       watcher(std::chrono::milliseconds(0));
    watcher.watch(image.image(), file);
    std::filesystem::last_write_time(file, base() + seconds(1));
    EXPECT_TRUE(QTest::qWaitFor([&image] { return image.changes() == 1; }));
    image.destroy();
    EXPECT_TRUE(QTest::qWaitFor([&watcher] { return !watcher.isPolling(); }));
    QCoreApplication::processEvents();
}

}  // namespace

}  // namespace QtRocket::Gui

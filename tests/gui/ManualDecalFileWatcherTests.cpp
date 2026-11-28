#include "ManualDecalFileWatcher.h"

#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/document/DecalImage.h"
#include "QtRocket/gui/util/DecalFileWatcher.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/util/Signal.h"
#include "RecordingGuardHook.h"
#include "document/TestAttachments.h"

// The tests' watcher of the decals' edited files: it keeps the watches as the application's does
// and fires one when the test says.

namespace QtRocket::Gui::Test
{

namespace
{

using ManualDecalFileWatcherTest = GuiTest;
using Watch                      = ManualDecalFileWatcher::Watch;

/// A decal image named @p name with bytes in memory.
[[nodiscard]] std::shared_ptr<DecalImage> imageNamed(const std::string& name)
{
    return std::make_shared<DecalImage>(
        name, std::make_shared<QtRocket::Test::MemoryAttachment>(name, "png"));
}

/// Counts the change events of an image.
struct CountChanges
{
    int* count;

    void operator()() const { ++*count; }
};

TEST_F(ManualDecalFileWatcherTest, FiresAWatchedImagesChangeWhenTheTestSays)
{
    ManualDecalFileWatcher            watcher;
    const std::shared_ptr<DecalImage> image   = imageNamed("decals/rocket.png");
    int                               changes = 0;
    const Signal<>::ScopedConnection  connection(image->changed().connect(CountChanges{&changes}));
    EXPECT_FALSE(watcher.isWatched(*image));
    EXPECT_FALSE(watcher.fire(*image));
    EXPECT_EQ(changes, 0);

    watcher.watch(image, std::filesystem::path("edit") / "OR_graphics1.png");
    EXPECT_TRUE(watcher.isWatched(*image));
    EXPECT_EQ(changes, 0);
    EXPECT_TRUE(watcher.fire(*image));
    EXPECT_EQ(changes, 1);
    EXPECT_EQ(watcher.fireAll(), 1U);
    EXPECT_EQ(changes, 2);
    EXPECT_EQ(watcher.currentWatches(),
              (std::vector<Watch>{{.imageName = "decals/rocket.png",
                                   .file = std::filesystem::path("edit") / "OR_graphics1.png"}}));
}

TEST_F(ManualDecalFileWatcherTest, ANewWatchOfAnImageReplacesItsEarlierOne)
{
    ManualDecalFileWatcher            watcher;
    const std::shared_ptr<DecalImage> image = imageNamed("rocket.png");
    const std::shared_ptr<DecalImage> other = imageNamed("fins.png");
    watcher.watch(image, "first.png");
    watcher.watch(other, "other.png");
    watcher.watch(image, "second.png");
    EXPECT_EQ(watcher.currentWatches(),
              (std::vector<Watch>{{.imageName = "fins.png", .file = "other.png"},
                                  {.imageName = "rocket.png", .file = "second.png"}}));
    EXPECT_EQ(watcher.watchHistory().size(), 3U);
    EXPECT_EQ(watcher.watchHistory().front(),
              (Watch{.imageName = "rocket.png", .file = "first.png"}));
}

TEST_F(ManualDecalFileWatcherTest, ACancelledOrDestroyedImageIsWatchedNoMore)
{
    ManualDecalFileWatcher            watcher;
    std::shared_ptr<DecalImage>       image = imageNamed("rocket.png");
    const std::shared_ptr<DecalImage> kept  = imageNamed("fins.png");
    watcher.watch(image, "rocket.png");
    watcher.watch(kept, "fins.png");
    watcher.cancel(*kept);
    EXPECT_FALSE(watcher.isWatched(*kept));
    EXPECT_FALSE(watcher.fire(*kept));
    // The watcher holds the image weakly: its design closed, it is gone.
    image.reset();
    EXPECT_TRUE(watcher.currentWatches().empty());
    EXPECT_EQ(watcher.fireAll(), 0U);
}

TEST_F(ManualDecalFileWatcherTest, WhatAListenerThrowsIsReported)
{
    // As the application's poll fires through Guard.
    const RecordingGuardHook          hook;
    ManualDecalFileWatcher            watcher;
    const std::shared_ptr<DecalImage> image = imageNamed("rocket.png");
    const Signal<>::ScopedConnection  connection(
        image->changed().connect([] { throw std::runtime_error("listener failed"); }));
    watcher.watch(image, "rocket.png");
    EXPECT_TRUE(watcher.fire(*image));
    ASSERT_EQ(hook.failures().size(), 1U);
    EXPECT_EQ(hook.failures().front().kind, Guard::Failure::Kind::EXCEPTION);
    EXPECT_TRUE(watcher.isWatched(*image));
}

TEST_F(ManualDecalFileWatcherTest, PollsAsJavasWatchService)
{
    // WatchServiceImpl.INTERVAL_MS, for the application's watcher.
    EXPECT_EQ(DecalFileWatcher::kPollIntervalMilliseconds, 1000);
}

}  // namespace

}  // namespace QtRocket::Gui::Test

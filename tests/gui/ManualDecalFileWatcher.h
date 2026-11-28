#pragma once

#include <cstddef>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "QtRocket/gui/util/DecalFileWatcher.h"

namespace QtRocket
{
class DecalImage;
}  // namespace QtRocket

namespace QtRocket::Gui::Test
{

/// The DecalFileWatcher of the tests (TestGuiServices): no timer and no file is read. It keeps
/// the watches as the application's watcher does (each image held weakly, a new watch of an
/// image in place of its earlier one) and fires one when the test says (fire(), fireAll()): as
/// the application's poll that finds the file changed, it fires the image's change event
/// through Guard (what a listener throws is reported). So a test of the decal editor changes no
/// file's time and waits for nothing.
class ManualDecalFileWatcher final : public DecalFileWatcher
{
public:
    /// A watch, as watch() was given it: the image by its name (so that nothing keeps it) and the
    /// file.
    struct Watch
    {
        std::string           imageName;
        std::filesystem::path file;

        [[nodiscard]] bool operator==(const Watch& other) const = default;
    };

    ManualDecalFileWatcher()                                         = default;
    ~ManualDecalFileWatcher() override                               = default;
    ManualDecalFileWatcher(const ManualDecalFileWatcher&)            = delete;
    ManualDecalFileWatcher& operator=(const ManualDecalFileWatcher&) = delete;
    ManualDecalFileWatcher(ManualDecalFileWatcher&&)                 = delete;
    ManualDecalFileWatcher& operator=(ManualDecalFileWatcher&&)      = delete;

    /// Fires the change event of @p image as a poll that found its file changed: whether it is
    /// watched (else nothing fires).
    [[nodiscard]] bool fire(const DecalImage& image) const;
    /// Fires the change event of every image watched, in the order of their watches: how many.
    [[nodiscard]] std::size_t fireAll() const;

    /// The watches of the images that are watched now, in the order they were made.
    [[nodiscard]] std::vector<Watch> currentWatches() const;
    /// Every watch() so far, in order, replaced and cancelled ones included.
    [[nodiscard]] const std::vector<Watch>& watchHistory() const noexcept { return m_history; }

    void               watch(const std::shared_ptr<const DecalImage>& image,
                             const std::filesystem::path&             file) override;
    void               cancel(const DecalImage& image) override;
    [[nodiscard]] bool isWatched(const DecalImage& image) const override;

private:
    /// A watch held: the image weakly.
    struct Held
    {
        std::weak_ptr<const DecalImage> image;
        Watch                           watch;
    };

    /// The live image of @p held, or null when it is gone.
    [[nodiscard]] static std::shared_ptr<const DecalImage> liveImage(const Held& held);
    /// Fires the change event of @p image through Guard.
    static void fireChange(const DecalImage& image);

    std::vector<Held>  m_watches;
    std::vector<Watch> m_history;
};

}  // namespace QtRocket::Gui::Test

#include "ManualDecalFileWatcher.h"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <memory>
#include <utility>
#include <vector>

#include <QString>

#include "QtRocket/document/DecalImage.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui::Test
{

std::shared_ptr<const DecalImage> ManualDecalFileWatcher::liveImage(const Held& held)
{
    return held.image.lock();
}

void ManualDecalFileWatcher::fireChange(const DecalImage& image)
{
    // The application's poll fires through Guard (DecalFileWatcher's class comment).
    static_cast<void>(
        Guard::run([&image] { image.fireChangeEvent(); }, QStringLiteral("DecalFileWatcher")));
}

bool ManualDecalFileWatcher::fire(const DecalImage& image) const
{
    for (const Held& held : m_watches)
    {
        if (const std::shared_ptr<const DecalImage> live = liveImage(held); live.get() == &image)
        {
            fireChange(*live);
            return true;
        }
    }
    return false;
}

std::size_t ManualDecalFileWatcher::fireAll() const
{
    // The images first: a listener may watch or cancel meanwhile.
    std::vector<std::shared_ptr<const DecalImage>> images;
    for (const Held& held : m_watches)
    {
        if (std::shared_ptr<const DecalImage> live = liveImage(held); live != nullptr)
        {
            images.push_back(std::move(live));
        }
    }
    for (const std::shared_ptr<const DecalImage>& image : images)
    {
        fireChange(*image);
    }
    return images.size();
}

std::vector<ManualDecalFileWatcher::Watch> ManualDecalFileWatcher::currentWatches() const
{
    std::vector<Watch> watches;
    for (const Held& held : m_watches)
    {
        if (liveImage(held) != nullptr)
        {
            watches.push_back(held.watch);
        }
    }
    return watches;
}

void ManualDecalFileWatcher::watch(const std::shared_ptr<const DecalImage>& image,
                                   const std::filesystem::path&             file)
{
    QTROCKET_ASSERT(image != nullptr);
    cancel(*image);
    const Watch made{.imageName = image->getName(), .file = file};
    m_watches.push_back({.image = image, .watch = made});
    m_history.push_back(made);
}

void ManualDecalFileWatcher::cancel(const DecalImage& image)
{
    // The watches of images that are gone go too.
    std::erase_if(m_watches, [&image](const Held& held) {
        const std::shared_ptr<const DecalImage> live = liveImage(held);
        return live == nullptr || live.get() == &image;
    });
}

bool ManualDecalFileWatcher::isWatched(const DecalImage& image) const
{
    return std::ranges::any_of(
        m_watches, [&image](const Held& held) { return liveImage(held).get() == &image; });
}

}  // namespace QtRocket::Gui::Test

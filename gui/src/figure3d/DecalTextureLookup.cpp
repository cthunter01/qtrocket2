#include "QtRocket/gui/figure3d/DecalTextureLookup.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "QtRocket/document/DecalImage.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/figure3d/Material3DFactory.h"
#include "QtRocket/figure3d/TextureSource.h"
#include "QtRocket/gui/figure3d/BuiltinTextures.h"
#include "QtRocket/gui/figure3d/TextureImage.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Signal.h"

namespace QtRocket::Gui
{

DecalTextureLookup::DecalTextureLookup(int maxTextureSize, ImageFinder images, Decoder decoder)
  : m_maxTextureSize(maxTextureSize), m_images(std::move(images)), m_decoder(std::move(decoder))
{
    QTROCKET_ASSERT(maxTextureSize > 0);
    QTROCKET_ASSERT(m_decoder != nullptr);
}

DecalTextureLookup::~DecalTextureLookup() = default;

DecalTextureLookup::ImageFinder DecalTextureLookup::imagesOf(const OpenRocketDocument& document)
{
    return [&document](std::string_view name) { return document.findDecalImage(name); };
}

bool DecalTextureLookup::loads(const TextureSource& source)
{
    const auto entry = resolve(source);
    if (entry == m_entries.end())
    {
        return false;
    }
    refresh(entry);
    return entry->second.loads;
}

Material3DFactory::TextureLoadCheck DecalTextureLookup::loadCheck()
{
    return [this](const TextureSource& source) { return loads(source); };
}

std::optional<DecalTextureLookup::Answer> DecalTextureLookup::answerFor(const TextureSource& source)
{
    const auto entry = resolve(source);
    if (entry == m_entries.end())
    {
        return std::nullopt;
    }
    if (!entry->second.version.has_value())
    {
        refresh(entry);
    }
    return Answer{
        .key = entry->first, .generation = entry->second.generation, .loads = entry->second.loads};
}

std::shared_ptr<const TextureImage> DecalTextureLookup::takeImage(const Answer& answer)
{
    const auto entry = m_entries.find(answer.key);
    if (entry == m_entries.end() || entry->second.generation != answer.generation ||
        !entry->second.loads)
    {
        return nullptr;
    }
    if (entry->second.texels != nullptr)
    {
        return std::exchange(entry->second.texels, nullptr);
    }
    return decode(*entry);
}

void DecalTextureLookup::clear() noexcept
{
    m_entries.clear();
}

std::optional<std::pair<DecalTextureLookup::ImageKey, std::shared_ptr<DecalImage>>>
DecalTextureLookup::keyOf(const TextureSource& source) const
{
    std::shared_ptr<DecalImage> designImage = m_images ? m_images(source.name) : nullptr;
    if (designImage == nullptr && source.kind == TextureSource::Kind::DOCUMENT_IMAGE)
    {
        // A design image the design lacks: nothing else is looked at (TextureSource).
        return std::nullopt;
    }
    ImageKey key = designImage != nullptr
                       ? ImageKey{.designImage = designImage.get(), .builtInName = {}}
                       : ImageKey{.designImage = nullptr, .builtInName = source.name};
    return std::pair{std::move(key), std::move(designImage)};
}

std::optional<DecalTextureLookup::Answer> DecalTextureLookup::knownAnswer(
    const TextureSource& source) const
{
    const auto key = keyOf(source);
    if (!key.has_value())
    {
        return std::nullopt;
    }
    const auto entry = m_entries.find(key->first);
    if (entry == m_entries.end() || !entry->second.version.has_value())
    {
        return std::nullopt;
    }
    return Answer{
        .key = entry->first, .generation = entry->second.generation, .loads = entry->second.loads};
}

DecalTextureLookup::Entries::iterator DecalTextureLookup::resolve(const TextureSource& source)
{
    auto resolved = keyOf(source);
    if (!resolved.has_value())
    {
        return m_entries.end();
    }
    std::shared_ptr<DecalImage> designImage = std::move(resolved->second);
    const auto [entry, inserted]            = m_entries.try_emplace(std::move(resolved->first));
    if (inserted && designImage != nullptr)
    {
        // DecalImageState: the image's changes counted from now on.
        Entry& made        = entry->second;
        made.designImage   = std::move(designImage);
        made.changeCounter = Signal<>::ScopedConnection(
            made.designImage->changed().connect([&made] { ++made.changes; }));
    }
    return entry;
}

DecalTextureLookup::ImageVersion DecalTextureLookup::currentVersion(const Entry& entry)
{
    ImageVersion version;
    if (entry.designImage == nullptr)
    {
        return version;
    }
    version.changes                                       = entry.changes;
    const std::optional<std::filesystem::path>& decalFile = entry.designImage->getDecalFile();
    if (!decalFile.has_value())
    {
        return version;
    }
    // Java: File.getAbsolutePath(), lastModified() (0 when it cannot be read) and length().
    std::error_code             error;
    const std::filesystem::path absolute = std::filesystem::absolute(*decalFile, error);
    version.decalFile                    = error ? *decalFile : absolute;
    const std::filesystem::file_time_type modified =
        std::filesystem::last_write_time(*version.decalFile, error);
    if (!error)
    {
        version.modified = modified;
    }
    const std::uintmax_t size = std::filesystem::file_size(*version.decalFile, error);
    version.size              = error ? 0 : size;
    return version;
}

void DecalTextureLookup::refresh(Entries::iterator entry)
{
    ImageVersion version = currentVersion(entry->second);
    if (entry->second.version == version)
    {
        return;
    }
    entry->second.version    = std::move(version);
    entry->second.generation = ++m_lastGeneration;
    entry->second.texels     = decode(*entry);
    entry->second.loads      = entry->second.texels != nullptr;
}

std::shared_ptr<const TextureImage> DecalTextureLookup::decode(const Entries::value_type& entry)
{
    const Result<std::vector<std::byte>> bytes =
        entry.second.designImage != nullptr ? entry.second.designImage->getBytes()
                                            : BuiltinTextures::bytes(entry.first.builtInName);
    if (!bytes.has_value())
    {
        return nullptr;
    }
    ++m_decodeCount;
    Result<TextureImage> image = m_decoder(*bytes, m_maxTextureSize);
    if (!image.has_value())
    {
        return nullptr;
    }
    return std::make_shared<const TextureImage>(std::move(*image));
}

}  // namespace QtRocket::Gui

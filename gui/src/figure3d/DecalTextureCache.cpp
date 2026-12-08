#include "QtRocket/gui/figure3d/DecalTextureCache.h"

#include <algorithm>
#include <expected>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "QtRocket/figure3d/TextureSource.h"
#include "QtRocket/gui/figure3d/DecalTextureLookup.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/GlTexture.h"
#include "QtRocket/gui/figure3d/TextureImage.h"
#include "QtRocket/gui/figure3d/TextureObject.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

DecalTextureCache::DecalTextureCache(DecalTextureLookup& lookup, TextureFactory factory)
  : m_lookup(&lookup), m_factory(std::move(factory))
{
    QTROCKET_ASSERT(m_factory != nullptr);
}

DecalTextureCache::~DecalTextureCache() = default;

DecalTextureCache::TextureFactory DecalTextureCache::openGlTextures(
    GlFunctions gl, TextureStateManager* textureStates)
{
    return [gl = std::move(gl),
            textureStates](const TextureImage& image) -> Result<std::unique_ptr<TextureObject>> {
        Result<std::unique_ptr<GlTexture>> texture = GlTexture::create(gl, image, textureStates);
        if (!texture.has_value())
        {
            return std::unexpected(std::move(texture.error()));
        }
        return std::unique_ptr<TextureObject>(std::move(*texture));
    };
}

const TextureObject* DecalTextureCache::textureFor(const TextureSource& source)
{
    const std::optional<DecalTextureLookup::Answer> answer = m_lookup->answerFor(source);
    if (!answer.has_value() || !answer->loads)
    {
        return nullptr;
    }
    const auto cached = m_textures.find(answer->key);
    if (cached != m_textures.end() && cached->second.generation == answer->generation)
    {
        return cached->second.texture.get();
    }

    // loadTextureUncached(): the texels the lookup decoded, uploaded.
    std::unique_ptr<TextureObject> texture;
    if (const std::shared_ptr<const TextureImage> image = m_lookup->takeImage(*answer);
        image != nullptr)
    {
        if (Result<std::unique_ptr<TextureObject>> made = m_factory(*image); made.has_value())
        {
            texture = std::move(*made);
        }
    }
    CachedTexture fresh{.generation = answer->generation, .texture = std::move(texture)};
    if (cached == m_textures.end())
    {
        return m_textures.emplace(answer->key, std::move(fresh)).first->second.texture.get();
    }
    // The texture of the image's older version is superseded.
    if (cached->second.texture != nullptr)
    {
        m_staleTextures.push_back(std::move(cached->second.texture));
    }
    cached->second = std::move(fresh);
    return cached->second.texture.get();
}

void DecalTextureCache::reclaimStaleTextures(std::span<const TextureObject* const> liveTextures)
{
    std::erase_if(m_staleTextures, [liveTextures](const std::unique_ptr<TextureObject>& texture) {
        if (std::ranges::find(liveTextures, texture.get()) != liveTextures.end())
        {
            return false;
        }
        texture->release();
        return true;
    });
}

void DecalTextureCache::release()
{
    for (auto& entry : m_textures)
    {
        if (entry.second.texture != nullptr)
        {
            entry.second.texture->release();
        }
    }
    for (const std::unique_ptr<TextureObject>& texture : m_staleTextures)
    {
        texture->release();
    }
    m_textures.clear();
    m_staleTextures.clear();
}

}  // namespace QtRocket::Gui

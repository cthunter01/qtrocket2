#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "QtRocket/figure3d/TextureSource.h"
#include "QtRocket/gui/figure3d/DecalTextureLookup.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/TextureImage.h"
#include "QtRocket/gui/figure3d/TextureObject.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

class TextureStateManager;

/// The textures of the 3D view's materials on the GPU, one per image and version: the half of
/// OpenRocket's DecalTextureCache (AppearanceFactory.java:267-414) that holds OpenGL objects. One
/// per OpenGL context, the renderer's (Java: one per renderer and its binder, "unfinished
/// appearances own GL textures, so they must stay scoped to a single renderer/context"), over the
/// view's DecalTextureLookup, which decided whether each image loads and decoded it.
///
/// textureFor() (getTexture()) gives the texture of the image a material's TextureSource names, as
/// the lookup last answered for it (DecalTextureLookup::answerFor(): the version of its last check,
/// at the scene's build or an appearance update, as Java's appearance keeps the texture its last
/// update gave it): the texture made for that answer, or one made now from the texels the lookup
/// decoded (DecalTextureLookup::takeImage(), uploaded by the TextureFactory: GlTexture::create()).
/// A texture made for an older answer of the same image is superseded: it waits in the stale
/// textures until reclaimStaleTextures() finds that nothing still uses it (Java: the appearances of
/// the committed scene; here the textures the caller names, as QtRocket's materials hold a source
/// and the binder asks for the texture at every bind) and releases it. One texture serves every
/// material of its image, whatever its edge mode: the binder sets the wrap and filters at each
/// bind.
///
/// Deviations from OpenRocket:
/// - The textures are made from what the lookup decoded at its check (Java decodes and uploads in
///   one step, in getTexture()), and found by the lookup's answer (the image and its generation)
///   instead of the image and its version token computed again.
/// - An upload that fails is remembered for that answer (no texture: the binder draws the paint)
///   until the image's next version, counted (failedUploads(), lastUploadError()) and logged as a
///   warning (qWarning(): "3D view: the texture of <image> was not uploaded: <error>"): Java's
///   GLException ends the frame.
///
/// Its textures are made and released with the context current; the lookup must outlive it, and
/// the TextureStateManager its textures tell (openGlTextures()) too. For the GUI thread only.
/// Neither copied nor moved.
class DecalTextureCache
{
public:
    /// Makes the texture of decoded texels (GlTexture::create() in the renderer's context: Java's
    /// Texture(ByteBuffer); a test's double, Java's TextureLoader).
    using TextureFactory =
        std::function<Result<std::unique_ptr<TextureObject>>(const TextureImage& image)>;

    /// A cache of the images @p lookup decodes, whose textures @p factory makes (not empty).
    DecalTextureCache(DecalTextureLookup& lookup, TextureFactory factory);
    /// The textures not released go with it: a GlTexture deletes its texture only while its context
    /// is current (release() first, with the context current).
    ~DecalTextureCache();

    DecalTextureCache(const DecalTextureCache&)            = delete;
    DecalTextureCache& operator=(const DecalTextureCache&) = delete;
    DecalTextureCache(DecalTextureCache&&)                 = delete;
    DecalTextureCache& operator=(DecalTextureCache&&)      = delete;

    /// The factory of GlTextures in @p gl's context (GlTexture::create()), which tell
    /// @p textureStates (may be null) when they are released.
    [[nodiscard]] static TextureFactory openGlTextures(GlFunctions          gl,
                                                       TextureStateManager* textureStates);

    /// The texture of the image @p source names (see the class comment), made now when the image's
    /// answer has none yet (the context must then be current); null when the image does not load
    /// (or @p source names none) or its upload failed. It stays valid until a texture for a newer
    /// answer of the same image is made and reclaimStaleTextures() or release() releases it.
    [[nodiscard]] const TextureObject* textureFor(const TextureSource& source);

    /// Releases the superseded textures that are not among @p liveTextures (the textures still in
    /// use; Java: those the committed scene's appearances hold), and forgets them
    /// (reclaimStaleTextures()). The context must be current when one is released. The renderer
    /// calls it with no live texture before it draws a frame: its binder asks textureFor() at every
    /// bind, so that a superseded texture is in use by no draw of the frames after.
    void reclaimStaleTextures(std::span<const TextureObject* const> liveTextures);

    /// Releases every texture, current and stale, and forgets them (cleanup()); the context must be
    /// current. The renderer calls it as it releases its OpenGL resources. The lookup keeps its
    /// answers (Java's cleanup() also forgets the images: DecalTextureLookup::clear()).
    void release();

    /// The texture textureFor() gives for @p source now, without making one: the texture made for
    /// the image's last answer (DecalTextureLookup::knownAnswer()); null when the image was never
    /// checked, does not load, has no texture for that answer yet or its upload failed.
    [[nodiscard]] const TextureObject* cachedTextureFor(const TextureSource& source) const;

    /// The images it has a texture (or a failed upload) for.
    [[nodiscard]] std::size_t size() const noexcept { return m_textures.size(); }
    /// The uploads that failed since it was made (or released): one per answer at most, as a
    /// failed answer is not tried again.
    [[nodiscard]] std::size_t failedUploads() const noexcept { return m_failedUploads; }
    /// The error of the last upload that failed (since it was made or released), nullopt for none.
    [[nodiscard]] const std::optional<Error>& lastUploadError() const noexcept
    {
        return m_lastUploadError;
    }
    /// The superseded textures it keeps until reclaimStaleTextures().
    [[nodiscard]] std::size_t staleCount() const noexcept { return m_staleTextures.size(); }

private:
    /// An upload of @p source's image failed with @p error: counted, logged, kept as the last.
    void uploadFailed(const TextureSource& source, Error error);

    /// The texture of one image, made for the answer of a generation (null: the upload failed).
    struct CachedTexture
    {
        std::uint64_t                  generation = 0;
        std::unique_ptr<TextureObject> texture;
    };

    DecalTextureLookup*                                   m_lookup;
    TextureFactory                                        m_factory;
    std::map<DecalTextureLookup::ImageKey, CachedTexture> m_textures;
    std::vector<std::unique_ptr<TextureObject>>           m_staleTextures;
    std::size_t                                           m_failedUploads = 0;
    std::optional<Error>                                  m_lastUploadError;
};

}  // namespace QtRocket::Gui

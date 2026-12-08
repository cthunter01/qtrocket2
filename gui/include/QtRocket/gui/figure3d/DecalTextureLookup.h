#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "QtRocket/figure3d/Material3DFactory.h"
#include "QtRocket/figure3d/TextureSource.h"
#include "QtRocket/gui/figure3d/TextureImage.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Signal.h"

namespace QtRocket
{
class DecalImage;
class OpenRocketDocument;
}  // namespace QtRocket

namespace QtRocket::Gui
{

/// The images of the 3D view's textures, found and decoded once per image and version: the half of
/// OpenRocket's DecalTextureCache (AppearanceFactory.java:267-414) that needs no OpenGL. Its
/// loads() is the Material3DFactory::TextureLoadCheck of the 3D view (loadCheck()): what the host
/// gives RocketMeshBuilder::prepareSnapshot() and SceneAppearanceUpdate::applyTo(), and what the
/// renderer's UnfinishedMaterialCache is made with; the renderer's DecalTextureCache (one per
/// OpenGL context) uploads what it decoded.
///
/// The OpenGL surface of a 3D view owns one for its whole life (Milestone 6 run 3, R4: made with
/// the surface, before any context, with the largest texture size the backend's probe read,
/// GlProbeReport::maxTextureSize): the host builds the scene's objects with it before the first
/// frame. The tests' headless surface has a check of its own, which decodes nothing.
///
/// A texture source (TextureSource, the core's name of a material's image) names:
/// - for TextureSource::Kind::DOCUMENT_IMAGE, the design's image of that name (the ImageFinder:
///   OpenRocketDocument::findDecalImage()), and nothing when the design has none;
/// - for TextureSource::Kind::BUILT_IN, the design's image of that name when the design has one
///   (O-M6-17: a design image of a built-in's name wins; 'Parallel booster staging' stores six,
///   byte for byte), else OpenRocket's built-in image (BuiltinTextures).
/// Each image is known by its identity (ImageKey: the DecalImage object, as Java's IdentityHashMap,
/// or a built-in's name) and its version: the number of times the design's image changed
/// (DecalImage::changed(), which the lookup counts from the first time it meets the image, as
/// Java's listener does), with its decal file's absolute path, modification time and size where it
/// has a decal file (getVersionToken(), AppearanceFactory.java:330-339: an external editor's save
/// makes a new version). A built-in image has one version for ever (ResourceDecalImage fires no
/// change, and its "decal file" exists nowhere).
///
/// loads() (Java: the texture loaded, getTexture()) checks the version of the source's image, and
/// decodes the image (its bytes, then TextureImage::decode() at most maxTextureSize() texels wide
/// and high) when it meets a new image or a new version; otherwise it answers what it answered
/// before. Every decode gets a new generation (Answer::generation, unique in the lookup), by which
/// the renderer's cache knows a texture it made from an older one is stale. The decoded texels
/// stay until the renderer's cache takes them for its upload (takeImage()), as the check and the
/// upload are apart in QtRocket.
///
/// Deviations from OpenRocket (where Java's check is the GL load itself, AppearanceFactory's
/// updateTexture() on the GL thread):
/// - An image that cannot be read or decoded is remembered with its version (Java removes it from
///   the cache and loads it again at the next check): the check is asked for every role of every
///   component at each build and appearance tick, and must never decode on each call (run 1's
///   rule). A new version (a change event, a decal file that changed or appeared) decodes again.
/// - The version is compared exactly, value by value (Java hashes it into a long, which two
///   versions may share), and the modification time with the file system's precision (Java's
///   File.lastModified(): milliseconds).
/// - A design image of a built-in's name wins over the built-in for a class or motor default
///   (O-M6-17); Java's default (ResourceDecalImage) reads the class path whatever the design holds.
///   The bytes are the same for every design OpenRocket wrote.
/// - Java's withDecalTextureCache() (a thread-local active cache) is not ported: the check is
///   given to whatever asks it.
///
/// For the GUI thread only. The design's images it met are held (std::shared_ptr) until clear() or
/// its end; the design its ImageFinder finds images in must outlive it, and it must outlive every
/// copy of loadCheck(). Neither copied nor moved (loadCheck() and the change slots refer to it).
class DecalTextureLookup
{
public:
    /// The design's image of a name (OpenRocketDocument::findDecalImage()), null when it has none.
    using ImageFinder = std::function<std::shared_ptr<DecalImage>(std::string_view name)>;
    /// Decodes the bytes of an image for a texture at most a size wide and high
    /// (TextureImage::decode(); a test's double counts the decodes, Java's TextureLoader).
    using Decoder =
        std::function<Result<TextureImage>(std::span<const std::byte> encoded, int maxTextureSize)>;

    /// The identity of an image: a design's image object (the lookup holds it, so that the address
    /// is never another image's while it is known), or a built-in image's name.
    struct ImageKey
    {
        /// The design's image, null for a built-in.
        const DecalImage* designImage = nullptr;
        /// The built-in image's name, empty for a design's image.
        std::string builtInName;

        [[nodiscard]] friend bool operator==(const ImageKey&, const ImageKey&) = default;
        /// An order of the keys, for a map: by the image's address (std::less: a total order),
        /// then by the name.
        [[nodiscard]] friend bool operator<(const ImageKey& a, const ImageKey& b) noexcept
        {
            if (a.designImage != b.designImage)
            {
                return std::less<const DecalImage*>{}(a.designImage, b.designImage);
            }
            return a.builtInName < b.builtInName;
        }
    };

    /// What the lookup answered at the last check of a source's image.
    struct Answer
    {
        /// The image.
        ImageKey key;
        /// The decode the answer comes from: unique in the lookup (never 0), a new one for each
        /// image and version decoded, also after clear().
        std::uint64_t generation = 0;
        /// Whether the image decoded (and may be drawn).
        bool loads = false;

        [[nodiscard]] friend bool operator==(const Answer&, const Answer&) = default;
    };

    /// A lookup of the design's images by @p images (empty: a design without images, as the
    /// tests' without a document) and of the built-in images, which decodes with @p decoder for
    /// textures at most @p maxTextureSize texels wide and high (positive: the GPU's
    /// GL_MAX_TEXTURE_SIZE, else a BugError).
    DecalTextureLookup(int maxTextureSize, ImageFinder images,
                       Decoder decoder = &TextureImage::decode);
    ~DecalTextureLookup();

    DecalTextureLookup(const DecalTextureLookup&)            = delete;
    DecalTextureLookup& operator=(const DecalTextureLookup&) = delete;
    DecalTextureLookup(DecalTextureLookup&&)                 = delete;
    DecalTextureLookup& operator=(DecalTextureLookup&&)      = delete;

    /// The finder of @p document's images (OpenRocketDocument::findDecalImage()); @p document must
    /// outlive the lookup it is given to.
    [[nodiscard]] static ImageFinder imagesOf(const OpenRocketDocument& document);

    /// The largest texture size it decodes for.
    [[nodiscard]] int maxTextureSize() const noexcept { return m_maxTextureSize; }

    /// Whether the image @p source names can be drawn (see the class comment): the
    /// TextureLoadCheck. False for a design image the design lacks.
    [[nodiscard]] bool loads(const TextureSource& source);
    /// loads() as Material3DFactory takes it: a function that calls loads() of this lookup.
    [[nodiscard]] Material3DFactory::TextureLoadCheck loadCheck();

    /// The answer of the last check of the image @p source names, without checking its version
    /// again (Java's appearance keeps the texture its last update gave it), or of a check now when
    /// the image was never checked; nullopt when @p source names no image (a design image the
    /// design lacks). The renderer's cache asks it at every bind.
    [[nodiscard]] std::optional<Answer> answerFor(const TextureSource& source);

    /// The answer of the last check of the image @p source names, as answerFor() gives it, but
    /// without a check: nullopt when the image was never checked (or the lookup was cleared since)
    /// or @p source names no image. Nothing is decoded or remembered (for a test, or a look at the
    /// renderer's textures: DecalTextureCache::cachedTextureFor()).
    [[nodiscard]] std::optional<Answer> knownAnswer(const TextureSource& source) const;

    /// The texels of @p answer's decode, for an upload: the texels kept since the check, handed
    /// over (the lookup forgets them), or decoded again when they were handed over before (a new
    /// context of the view uploads again); null when @p answer is not the image's current answer,
    /// is one of an image that does not load, or the image no longer decodes.
    [[nodiscard]] std::shared_ptr<const TextureImage> takeImage(const Answer& answer);

    /// The number of images it knows (that it was asked about since it was made or cleared).
    [[nodiscard]] std::size_t size() const noexcept { return m_entries.size(); }
    /// The number of decodes so far (the checks of a new image or version, and the decodes of
    /// takeImage()).
    [[nodiscard]] std::size_t decodeCount() const noexcept { return m_decodeCount; }

    /// Forgets every image and answer, and stops counting the design images' changes (Java's
    /// DecalTextureCache.clear(): the listeners removed). The generations go on.
    void clear() noexcept;

private:
    /// What an image's version is made of (getVersionToken()).
    struct ImageVersion
    {
        /// The times the design's image changed since the lookup met it.
        std::uint64_t changes = 0;
        /// The decal file's absolute path, its modification time (nullopt when it cannot be read)
        /// and its size (0 when it cannot be read); none without a decal file.
        std::optional<std::filesystem::path>           decalFile;
        std::optional<std::filesystem::file_time_type> modified;
        std::uintmax_t                                 size = 0;

        [[nodiscard]] friend bool operator==(const ImageVersion&, const ImageVersion&) = default;
    };

    /// What the lookup knows of one image.
    struct Entry
    {
        /// The design's image, null for a built-in.
        std::shared_ptr<DecalImage> designImage;
        /// The design image's changes counted (its changed() connected to them).
        std::uint64_t              changes = 0;
        Signal<>::ScopedConnection changeCounter;
        /// The version of the last decode, nullopt before the first.
        std::optional<ImageVersion> version;
        std::uint64_t               generation = 0;
        bool                        loads      = false;
        /// The texels of the last decode, until takeImage() hands them over.
        std::shared_ptr<const TextureImage> texels;
    };
    using Entries = std::map<ImageKey, Entry>;

    /// The key and the design's image of the image @p source names (resolve()'s rule: a design
    /// image of the name wins over a built-in); nullopt for a design image the design lacks.
    [[nodiscard]] std::optional<std::pair<ImageKey, std::shared_ptr<DecalImage>>> keyOf(
        const TextureSource& source) const;
    /// The entry of the image @p source names, made when the image is new; end() for none.
    [[nodiscard]] Entries::iterator resolve(const TextureSource& source);
    /// The version the image of @p entry has now.
    [[nodiscard]] static ImageVersion currentVersion(const Entry& entry);
    /// Decodes the image of @p entry again when its version is not @p version's of the last decode.
    void refresh(Entries::iterator entry);
    /// The image of @p entry decoded now, or null when it cannot be read or decoded.
    [[nodiscard]] std::shared_ptr<const TextureImage> decode(const Entries::value_type& entry);

    int         m_maxTextureSize;
    ImageFinder m_images;
    Decoder     m_decoder;
    Entries     m_entries;
    /// The last generation given (0: none yet).
    std::uint64_t m_lastGeneration = 0;
    std::size_t   m_decodeCount    = 0;
};

}  // namespace QtRocket::Gui

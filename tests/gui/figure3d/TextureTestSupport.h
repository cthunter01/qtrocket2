#pragma once

// What the tests of the 3D view's textures share (TextureImage, the decal texture lookup and
// cache, GlTexture; their gl suites too): images encoded the way a design stores them, a design
// image of such bytes, a decoder that counts, and textures without OpenGL (OpenRocket's tests mock
// Texture and fake the TextureLoader, AppearanceFactoryTest).

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <QImage>
#include <QOpenGLFunctions_3_2_Core>

#include "QtRocket/document/DecalImage.h"
#include "QtRocket/figure3d/ComponentAppearanceSnapshot.h"
#include "QtRocket/gui/figure3d/DecalTextureCache.h"
#include "QtRocket/gui/figure3d/DecalTextureLookup.h"
#include "QtRocket/gui/figure3d/TextureObject.h"

namespace QtRocket::Gui::Test
{

/// The largest texture size the GL-free tests decode for (llvmpipe's GL_MAX_TEXTURE_SIZE).
inline constexpr int kTestMaxTextureSize = 16384;

/// The bytes of @p image encoded in the format @p format ("png", "jpeg"), as a file holds them.
[[nodiscard]] std::vector<std::byte> encodedImage(const QImage& image, const char* format);

/// The PNG bytes of a @p width x @p height image of one opaque colour.
[[nodiscard]] std::vector<std::byte> solidPng(int width, int height);

/// A design's image named @p name whose bytes are @p bytes (a MemoryAttachment's).
[[nodiscard]] std::shared_ptr<DecalImage> designImage(const std::string&     name,
                                                      std::vector<std::byte> bytes);

/// The finder of a design that has the image @p image alone (DecalTextureLookup::ImageFinder).
[[nodiscard]] DecalTextureLookup::ImageFinder designWith(std::shared_ptr<DecalImage> image);

/// A role of a component whose appearance is white paint, shine 0 and a decal of the image named
/// @p imageName at no offset, centre 0, scale 1, rotation 0 and the edge mode CLAMP
/// (AppearanceFactoryTest.componentWithDecal()).
[[nodiscard]] ComponentAppearanceSnapshot snapshotWithDecal(const std::string& imageName);

/// A decoder that counts its decodes and decodes nothing: every image is one white texel
/// (AppearanceFactoryTest's TextureLoader, which ignores the image).
class CountingFakeDecoder
{
public:
    /// The decoder, for a DecalTextureLookup; this object must outlive it.
    [[nodiscard]] DecalTextureLookup::Decoder decoder();
    /// How often it decoded.
    [[nodiscard]] int decodes() const noexcept { return m_decodes; }

private:
    int m_decodes = 0;
};

/// The textures a DecalTextureCache made through factory(), without OpenGL (OpenRocket's mocked
/// Texture): each gets the next name from 1, and counts its releases here, also after the cache
/// dropped it; the next uploads fail when the test says (failNextUploads(): a driver that refuses).
class FakeTextures
{
public:
    FakeTextures();

    /// The factory, for a DecalTextureCache (its textures count their releases here).
    [[nodiscard]] DecalTextureCache::TextureFactory factory();
    /// How many textures it made (Java: the loads).
    [[nodiscard]] int made() const noexcept;
    /// How many uploads it was asked for (made, or failed).
    [[nodiscard]] int uploads() const noexcept;
    /// How often the texture named @p id was released (0 for a name it never gave).
    [[nodiscard]] int releasesOf(GLuint id) const noexcept;
    /// The next @p count uploads fail (with uploadFailure()'s message), making nothing.
    void failNextUploads(int count) noexcept;
    /// The message of a failed upload.
    [[nodiscard]] static std::string_view uploadFailure();

private:
    /// What the factory and the textures share.
    struct State
    {
        /// The releases of each texture made, by its name - 1.
        std::vector<int> releases;
        int              uploads  = 0;
        int              failures = 0;
    };
    std::shared_ptr<State> m_state;
};

}  // namespace QtRocket::Gui::Test

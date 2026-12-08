#include "TextureTestSupport.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QBuffer>
#include <QByteArray>
#include <QColor>
#include <QIODevice>
#include <QImage>
#include <QImageReader>
#include <QOpenGLFunctions_3_2_Core>
#include <QtEnvironmentVariables>

#include <gtest/gtest.h>

#include "QtRocket/document/DecalImage.h"
#include "QtRocket/figure3d/CapturedAppearance.h"
#include "QtRocket/figure3d/ComponentAppearanceSnapshot.h"
#include "QtRocket/gui/figure3d/DecalTextureCache.h"
#include "QtRocket/gui/figure3d/DecalTextureLookup.h"
#include "QtRocket/gui/figure3d/TextureImage.h"
#include "QtRocket/gui/figure3d/TextureObject.h"
#include "QtRocket/rocket/Appearance.h"
#include "QtRocket/rocket/Decal.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Error.h"
#include "document/TestAttachments.h"

namespace QtRocket::Gui::Test
{

namespace
{

/// A texture without OpenGL: its name, and its releases counted in the log it shares.
class FakeTexture final : public TextureObject
{
public:
    FakeTexture(GLuint id, std::shared_ptr<std::vector<int>> releases)
      : m_id(id), m_releases(std::move(releases))
    {
    }

    [[nodiscard]] GLuint id() const noexcept override { return m_id; }
    void                 release() override { ++m_releases->at(m_id - 1); }

private:
    GLuint                            m_id;
    std::shared_ptr<std::vector<int>> m_releases;
};

/// Loads Qt's image format plugins in the process of the gl suites (QTROCKET_TEST_OPENGL set)
/// before its first OpenGL context, and does nothing in any other test process. The gl suites
/// of the 3D view's textures (and the example renders after them) decode images while a context
/// is current, and QImageReader then loads every image plugin (to ask each whether it reads the
/// bytes). A library loaded after Mesa's driver changes the order in which glibc finalizes the
/// libraries at exit: Mesa's driver (libGLX_mesa, libgallium) is then finalized before glvnd's
/// libGLX tears its displays down, and LeakSanitizer (the asan preset) reports the driver's own
/// allocations of the first context (glXChooseFBConfig) and of glGenerateMipmap as leaked
/// (measured with Mesa 26.2.4 and Qt 6.11: 368 bytes in 3 allocations; none when the plugins
/// load first, nor when dlclose is a no-op). QtRocket's own allocations are not concerned.
class ImagePluginsBeforeOpenGl final : public testing::Environment
{
public:
    void SetUp() override
    {
        if (!qEnvironmentVariableIsSet("QTROCKET_TEST_OPENGL"))
        {
            return;
        }
        // Bytes no plugin reads: every plugin is asked, so every plugin is loaded.
        QByteArray none("no image");
        QBuffer    buffer(&none);
        buffer.open(QIODevice::ReadOnly);
        QImageReader reader(&buffer);
        reader.setDecideFormatFromContent(true);
        static_cast<void>(reader.read());
    }
};

// GoogleTest takes the environment over (registered as its tests are: at static initialization).
// NOLINTNEXTLINE(bugprone-throwing-static-initialization): GoogleTest's registration
[[maybe_unused]] const testing::Environment* const kImagePluginsBeforeOpenGl =
    testing::AddGlobalTestEnvironment(std::make_unique<ImagePluginsBeforeOpenGl>().release());

}  // namespace

std::vector<std::byte> encodedImage(const QImage& image, const char* format)
{
    QByteArray data;
    QBuffer    buffer(&data);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, format);
    std::vector<std::byte> bytes(static_cast<std::size_t>(data.size()));
    if (!bytes.empty())
    {
        std::memcpy(bytes.data(), data.constData(), bytes.size());
    }
    return bytes;
}

std::vector<std::byte> solidPng(int width, int height)
{
    QImage image(width, height, QImage::Format_ARGB32);
    image.fill(QColor(200, 100, 50));
    return encodedImage(image, "png");
}

std::shared_ptr<DecalImage> designImage(const std::string& name, std::vector<std::byte> bytes)
{
    return std::make_shared<DecalImage>(
        name, std::make_shared<QtRocket::Test::MemoryAttachment>(name, std::move(bytes)));
}

DecalTextureLookup::ImageFinder designWith(std::shared_ptr<DecalImage> image)
{
    return [image = std::move(image)](std::string_view name) {
        return name == image->getName() ? image : nullptr;
    };
}

ComponentAppearanceSnapshot snapshotWithDecal(const std::string& imageName)
{
    const Appearance appearance(Color(255, 255, 255), 0.0,
                                Decal(Coordinate(), Coordinate(), Coordinate(1.0, 1.0), 0.0,
                                      imageName, Decal::EdgeMode::CLAMP));
    return ComponentAppearanceSnapshot{.appearance          = CapturedAppearance::of(appearance),
                                       .finish              = {},
                                       .scaleTextureFromTop = true};
}

DecalTextureLookup::Decoder CountingFakeDecoder::decoder()
{
    return [this](std::span<const std::byte> /*encoded*/,
                  int /*maxTextureSize*/) -> Result<TextureImage> {
        ++m_decodes;
        return TextureImage(1, 1, std::vector<std::uint8_t>{255, 255, 255, 255});
    };
}

FakeTextures::FakeTextures() : m_state(std::make_shared<State>()) { }

DecalTextureCache::TextureFactory FakeTextures::factory()
{
    return
        [state = m_state](const TextureImage& /*image*/) -> Result<std::unique_ptr<TextureObject>> {
            ++state->uploads;
            if (state->failures > 0)
            {
                --state->failures;
                return QtRocket::fail(ErrorCode::IO, std::string(uploadFailure()));
            }
            state->releases.push_back(0);
            return std::make_unique<FakeTexture>(
                static_cast<GLuint>(state->releases.size()),
                std::shared_ptr<std::vector<int>>(state, &state->releases));
        };
}

int FakeTextures::made() const noexcept
{
    return static_cast<int>(m_state->releases.size());
}

int FakeTextures::uploads() const noexcept
{
    return m_state->uploads;
}

int FakeTextures::releasesOf(GLuint id) const noexcept
{
    return id >= 1 && id <= m_state->releases.size() ? m_state->releases[id - 1] : 0;
}

void FakeTextures::failNextUploads(int count) noexcept
{
    m_state->failures = count;
}

std::string_view FakeTextures::uploadFailure()
{
    return "injected: the driver refuses the texture";
}

}  // namespace QtRocket::Gui::Test

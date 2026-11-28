#pragma once

#include <cstddef>
#include <filesystem>
#include <span>

#include <QByteArray>
#include <QImage>
#include <QSize>
#include <QString>

namespace QtRocket::Gui::Test
{

/// What a test may check of an image QtRocket wrote or put somewhere: whether Qt reads it, as
/// which format, and its size. The GUI tests make no pixel assertions on images that hold text (a
/// design view's preview or capture, a plot): they check these, and what was painted through a
/// RecordingPaintDevice. image is the decoded image for the one exception, the textures QtRocket
/// generates itself without text (util/TextureCreationService's: exact sizes and Java's relational
/// checks on their pixels).
struct ImageReadback
{
    /// Whether Qt read an image.
    bool valid{false};
    /// The format Qt found from the content, lower case ("png", "jpeg", "gif"); empty when it
    /// found none, and for the clipboard's image, which has no format.
    QByteArray format;
    /// The image's size in pixels; empty when it is not valid.
    QSize size;
    /// Qt's reason when it is not valid (QImageReader::errorString()); empty otherwise.
    QString error;
    /// The decoded image (null when it is not valid): pixels only for the generated textures.
    QImage image;
};

/// The image in the file @p file, its format found from its content (never from its name).
[[nodiscard]] ImageReadback readImageFile(const std::filesystem::path& file);

/// The image of the bytes @p bytes (a zip entry, a decal image's DecalImage::getBytes()), its
/// format found from the content.
[[nodiscard]] ImageReadback readImageBytes(const QByteArray& bytes);

/// readImageBytes() of the core's bytes.
[[nodiscard]] ImageReadback readImageBytes(std::span<const std::byte> bytes);

/// The image on the application's clipboard (QClipboard::image()), without a format. The test that
/// put it there clears the clipboard afterwards (GuiTest fails a test that leaves content on it).
[[nodiscard]] ImageReadback readClipboardImage();

}  // namespace QtRocket::Gui::Test

#include "ImageReadback.h"

#include <cstddef>
#include <cstring>
#include <filesystem>
#include <span>

#include <QBuffer>
#include <QByteArray>
#include <QClipboard>
#include <QGuiApplication>
#include <QIODevice>
#include <QImage>
#include <QImageReader>
#include <QString>
#include <QtTypes>

#include "QtRocket/gui/util/QtStrings.h"

namespace QtRocket::Gui::Test
{

namespace
{

/// What @p reader reads, its format found from the content.
[[nodiscard]] ImageReadback readWith(QImageReader& reader)
{
    reader.setDecideFormatFromContent(true);
    ImageReadback readback;
    readback.format = reader.format().toLower();
    readback.image  = reader.read();
    readback.valid  = !readback.image.isNull();
    if (readback.valid)
    {
        readback.size = readback.image.size();
    }
    else
    {
        readback.error = reader.errorString();
    }
    return readback;
}

}  // namespace

ImageReadback readImageFile(const std::filesystem::path& file)
{
    QImageReader reader(QtStrings::fromPath(file));
    return readWith(reader);
}

ImageReadback readImageBytes(const QByteArray& bytes)
{
    QByteArray data = bytes;
    QBuffer    buffer(&data);
    if (!buffer.open(QIODevice::ReadOnly))
    {
        ImageReadback failed;
        failed.error = buffer.errorString();
        return failed;
    }
    QImageReader reader(&buffer);
    return readWith(reader);
}

ImageReadback readImageBytes(std::span<const std::byte> bytes)
{
    // A copy of the bytes (std::byte and char have the same representation).
    QByteArray data(static_cast<qsizetype>(bytes.size()), '\0');
    if (!bytes.empty())
    {
        std::memcpy(data.data(), bytes.data(), bytes.size());
    }
    return readImageBytes(data);
}

ImageReadback readClipboardImage()
{
    ImageReadback readback;
    readback.image = QGuiApplication::clipboard()->image();
    readback.valid = !readback.image.isNull();
    if (readback.valid)
    {
        readback.size = readback.image.size();
    }
    return readback;
}

}  // namespace QtRocket::Gui::Test

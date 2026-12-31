#include "QtRocket/gui/util/DesignImageReader.h"

#include <cstddef>
#include <span>

#include <QByteArray>
#include <QByteArrayView>
#include <QIODevice>
#include <QImage>
#include <QImageReader>
#include <QSize>
#include <QtTypes>

#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

namespace
{

/// The bytes of @p encoded as a QByteArray that refers to them.
[[nodiscard]] QByteArray referringTo(std::span<const std::byte> encoded)
{
    const QByteArrayView view(encoded.data(), static_cast<qsizetype>(encoded.size()));
    return QByteArray::fromRawData(view.data(), view.size());
}

/// The error code of a picture QImageReader could not read.
[[nodiscard]] ErrorCode readErrorCode(QImageReader::ImageReaderError error)
{
    switch (error)
    {
        case QImageReader::FileNotFoundError:
        case QImageReader::DeviceError:
            return ErrorCode::IO;
        case QImageReader::UnsupportedFormatError:
            return ErrorCode::UNSUPPORTED_FORMAT;
        case QImageReader::InvalidDataError:
        case QImageReader::UnknownError:
            break;
    }
    return ErrorCode::PARSE;
}

}  // namespace

DesignImageReader::DesignImageReader(std::span<const std::byte> encoded)
  : m_data(referringTo(encoded)), m_buffer(&m_data)
{
    m_buffer.open(QIODevice::ReadOnly);
    m_reader.setDevice(&m_buffer);
    m_reader.setDecideFormatFromContent(true);
    m_reader.setAutoTransform(false);
    // Asked first: size() and read() would parse an SVG. "svg" or "svgz".
    m_isSvg = m_reader.format().startsWith("svg");
}

DesignImageReader::~DesignImageReader() = default;

QSize DesignImageReader::headerSize() const
{
    return m_isSvg ? QSize() : m_reader.size();
}

Result<QImage> DesignImageReader::read()
{
    if (m_isSvg)
    {
        return fail(ErrorCode::UNSUPPORTED_FORMAT, "An SVG picture inside a design is not read");
    }
    QImage image = m_reader.read();
    if (image.isNull())
    {
        return fail(readErrorCode(m_reader.error()), QtStrings::toUtf8(m_reader.errorString()));
    }
    return image;
}

}  // namespace QtRocket::Gui

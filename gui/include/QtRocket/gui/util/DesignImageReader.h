#pragma once

#include <cstddef>
#include <span>

#include <QBuffer>
#include <QByteArray>
#include <QImage>
#include <QImageReader>
#include <QSize>

#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

/// Reads a decal image of a design with Qt's image readers: the one way from its bytes to pixels,
/// for the 3D view's textures (TextureImage::decode()), the texture list's hover preview
/// (DecalListModel) and the preview of "Save decal images" (ExportDecalSelectionDialog). A
/// picture that a text of a design names (an <img> in a component's name, say) does not come here:
/// Qt would load it itself, an SVG in a data: URL too, so no text of a design is ever shown as
/// rich text (QtStrings::plainToolTip(), Strings::escapeMarkup() in the core, Qt::PlainText).
///
/// The format is decided from the bytes alone, whatever the picture is called, and an SVG picture
/// is refused, a compressed one (.svgz) too: a design comes from anywhere, and an SVG is a whole
/// document, with a parser and a renderer of its own behind Qt's image plugin qsvg (decision
/// O-M9-6). QtRocket's packages leave that plugin out where they can; macdeployqt always copies it.
/// OpenRocket shows no SVG in these places either: neither ImageIO nor STB reads one. Whether the
/// bytes are an SVG is the plugin's own answer (QImageReader::format(): it looks at the first 4096
/// bytes, unpacked if they are compressed, and parses nothing), so that no picture it would take
/// reaches its parser. Without the plugin Qt knows no such format, and refuses the picture as any
/// unknown one.
///
/// A picture's orientation metadata is ignored (QImageReader's autoTransform off), as OpenRocket's
/// readers ignore it. QtRocket's own icons (util/Icons, util/SvgIconEngine) and the file a user
/// picks for a fin's outline (util/CustomFinImporter) are not read here.
///
/// For one picture; neither copied nor moved. Needs a QGuiApplication (Qt's image plugins).
class DesignImageReader
{
public:
    /// A reader of the picture @p encoded, whose bytes are not copied: they must outlive the
    /// reader.
    explicit DesignImageReader(std::span<const std::byte> encoded);
    ~DesignImageReader();

    DesignImageReader(const DesignImageReader&)            = delete;
    DesignImageReader& operator=(const DesignImageReader&) = delete;
    DesignImageReader(DesignImageReader&&)                 = delete;
    DesignImageReader& operator=(DesignImageReader&&)      = delete;

    /// The size the picture's header gives, before anything is decoded; an invalid size for a
    /// header that gives none, for bytes that are no picture and for an SVG.
    [[nodiscard]] QSize headerSize() const;

    /// The picture (its first image), never null; an error of ErrorCode::UNSUPPORTED_FORMAT for an
    /// SVG and for bytes Qt reads no image format from, and of ErrorCode::PARSE for a picture that
    /// does not decode. To be called once.
    [[nodiscard]] Result<QImage> read();

private:
    QByteArray   m_data;
    QBuffer      m_buffer;
    QImageReader m_reader;
    bool         m_isSvg = false;
};

}  // namespace QtRocket::Gui

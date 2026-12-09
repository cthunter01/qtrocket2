#include "QtRocket/gui/figure/DesignViewImage.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <QBuffer>
#include <QByteArray>
#include <QColor>
#include <QIODevice>
#include <QImage>
#include <QImageWriter>
#include <QPaintDevice>
#include <QPainter>
#include <QPoint>
#include <QRegion>
#include <QSize>
#include <QString>
#include <QWidget>
#include <Qt>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/gui/figure/DesignPhysics.h"
#include "QtRocket/gui/figure/DesignViewColors.h"
#include "QtRocket/gui/figure/RocketFigure.h"
#include "QtRocket/gui/figure/RocketInfo.h"
#include "QtRocket/gui/figure/RocketPanel.h"
#include "QtRocket/gui/figure/ScopedRocketInfoView.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/ThemeColors.h"
#include "QtRocket/preferences/PreferenceKeys.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/MathUtil.h"
#include "QtRocket/util/Strings.h"

namespace QtRocket::Gui
{

namespace
{

/// A name of RocketPanel.VIEW_TYPE and the view it stands for (nullopt: a 3D view's).
struct ViewTypeName
{
    std::string_view          name;
    std::optional<FigureView> view;
};

/// VIEW_TYPE.values() without SEPARATOR, which fromName() skips, in Java's order.
constexpr std::array kViewTypeNames{
    ViewTypeName{.name = "TopView", .view = FigureView::TOP},
    ViewTypeName{.name = "SideView", .view = FigureView::SIDE},
    ViewTypeName{.name = "BackView", .view = FigureView::BACK},
    ViewTypeName{.name = "Figure3D", .view = std::nullopt},
    ViewTypeName{.name = "Unfinished", .view = std::nullopt},
    ViewTypeName{.name = "Finished", .view = std::nullopt},
};

/// Java's (int) Math.round(value) of the scaled sizes, which are positive and far inside int's
/// range for any image Qt can hold.
[[nodiscard]] int roundedPixels(double value) noexcept
{
    return static_cast<int>(MathUtil::javaRound(value));
}

}  // namespace

int DesignViewImage::renderHeight(int holderHeight, int minHeight, int maxHeight) noexcept
{
    // resolveRenderHeight(), operation for operation.
    int base = holderHeight > 0 ? holderHeight : kUnlaidHeight;
    if (maxHeight > 0)
    {
        base = std::min(base, maxHeight);
    }
    if (minHeight > 0)
    {
        base = std::max(base, minHeight);
    }
    return std::max(base, 1);
}

std::optional<DesignViewImage::PreviewLayout> DesignViewImage::previewLayout(QSize source,
                                                                             int   targetWidth,
                                                                             int   minHeight,
                                                                             int maxHeight) noexcept
{
    if (source.width() <= 0 || source.height() <= 0 || targetWidth <= 0)
    {
        return std::nullopt;
    }

    // Step 1: scale the image so its width matches the requested target while keeping aspect
    // ratio.
    double widthScale   = targetWidth / static_cast<double>(source.width());
    int    scaledWidth  = targetWidth;
    int    scaledHeight = roundedPixels(source.height() * widthScale);

    // Step 2: if that height would exceed the allowed maximum, recompute using the max height
    // instead.
    if (maxHeight > 0 && scaledHeight > maxHeight)
    {
        widthScale   = maxHeight / static_cast<double>(source.height());
        scaledWidth  = roundedPixels(source.width() * widthScale);
        scaledHeight = maxHeight;
    }
    scaledWidth  = std::max(scaledWidth, 1);
    scaledHeight = std::max(scaledHeight, 1);

    // Step 3: determine the final canvas size, padding to meet minHeight/targetWidth when
    // necessary.
    const int canvasWidth  = std::max(targetWidth, scaledWidth);
    int       canvasHeight = scaledHeight;
    if (minHeight > 0 && canvasHeight < minHeight)
    {
        canvasHeight = minHeight;
    }
    if (maxHeight > 0 && canvasHeight > maxHeight)
    {
        canvasHeight = maxHeight;
    }

    // Step 4: the scaled image centred on the canvas.
    return PreviewLayout{
        .scaled = QSize(scaledWidth, scaledHeight),
        .canvas = QSize(canvasWidth, canvasHeight),
        .offset = QPoint((canvasWidth - scaledWidth) / 2, (canvasHeight - scaledHeight) / 2)};
}

QImage DesignViewImage::scaleForPreview(const QImage& source, int targetWidth, int minHeight,
                                        int maxHeight)
{
    const std::optional<PreviewLayout> layout =
        previewLayout(source.size(), targetWidth, minHeight, maxHeight);
    if (!layout.has_value())
    {
        return source;
    }

    // The resampling (Java: drawImage() into a new image of the scaled size, bicubic).
    QImage scaled =
        source.size() == layout->scaled
            ? source
            : source.scaled(layout->scaled, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    scaled = scaled.convertToFormat(QImage::Format_ARGB32);
    scaled.setDevicePixelRatio(1.0);
    if (!layout->isLetterboxed())
    {
        return scaled;
    }

    // Centre the scaled image on a background tinted to the current UI theme.
    QImage canvas(layout->canvas, QImage::Format_ARGB32);
    canvas.setDevicePixelRatio(1.0);
    canvas.fill(ThemeColors::color(ThemeColors::Key::BACKGROUND));
    QPainter painter(&canvas);
    painter.drawImage(layout->offset, scaled);
    painter.end();
    return canvas;
}

std::optional<FigureView> DesignViewImage::previewViewOf(std::string_view name)
{
    for (const ViewTypeName& type : kViewTypeNames)
    {
        if (Strings::javaEqualsIgnoreCase(type.name, name))
        {
            return type.view;
        }
    }
    // generatePreviewImage(): fromName() gave null, so the side view.
    return FigureView::SIDE;
}

std::optional<FigureView> DesignViewImage::filePreviewView(const Preferences& preferences)
{
    const std::string name =
        preferences.getString(PreferenceKeys::kFilePreviewViewType, "SideView");
    return previewViewOf(name);
}

Result<std::vector<std::byte>> DesignViewImage::pngBytes(const QImage& image)
{
    QByteArray bytes;
    QBuffer    buffer(&bytes);
    if (!buffer.open(QIODevice::WriteOnly))
    {
        return fail(ErrorCode::IO, QtStrings::toUtf8(buffer.errorString()));
    }
    QImageWriter writer(&buffer, QByteArrayLiteral("png"));
    if (!writer.write(image))
    {
        return fail(ErrorCode::IO, QtStrings::toUtf8(writer.errorString()));
    }
    buffer.close();
    const std::span<const std::byte> data =
        std::as_bytes(std::span(bytes.constData(), static_cast<std::size_t>(bytes.size())));
    return std::vector<std::byte>(data.begin(), data.end());
}

QImage DesignViewImage::render2D(RocketPanel& panel, FigureView view, QSize renderBounds)
{
    const DesignViewImage image(panel, view, renderBounds);
    return image.image();
}

DesignViewImage::DesignViewImage(RocketPanel& panel, FigureView view, QSize renderBounds)
  : m_figure(makeChild<RocketFigure>(&panel, panel.document().getRocket(), panel.preferences(),
                                     panel.figure().figureDotsPerInch())),
    m_info(&panel.physics().info())
{
    RocketFigure& figure = *m_figure;
    figure.setObjectName(QStringLiteral("previewFigure"));
    // Hidden for good: a figure made while the panel is not shown would otherwise show with it.
    figure.setAttribute(Qt::WA_DontShowOnScreen);
    figure.hide();

    // Create a temporary figure for rendering: the view at rotation 0, the carets drawn.
    figure.setView(view);
    figure.setDrawCarets(true);

    // Apply custom background color to preview figure (an invalid colour: the theme's).
    figure.setCustomBackgroundColor(
        DesignViewColors::customColor(panel.document().getDocumentPreferences(),
                                      panel.preferences(), DesignViewColors::Item::BACKGROUND_2D)
            .value_or(QColor()));

    // OpenRocket bug 90: the carets of the image's own view at its rotation 0 (rotation(true):
    // less a quarter turn in the top view), from the panel's numbers. Java adds the live view's
    // carets, placed for the live view and its rotation.
    const DesignPhysics::CaretPositions carets = DesignPhysics::caretPositions(
        panel.physics().physics(), figure.view(), figure.rotation(true));
    m_cpCaret.setPosition(carets.cpX, carets.cpY);
    m_cgCaret.setPosition(carets.cgX, carets.cgY);
    figure.addRelativeExtra(m_cpCaret);
    figure.addRelativeExtra(m_cgCaret);
    figure.addAbsoluteExtra(*m_info);

    // Scale and layout the figure (scaleTo(Dimension): the fit; nothing for empty bounds).
    figure.scaleToFit(renderBounds);
    figure.updateFigure();

    // Determine canvas size, and lay the figure out at it.
    m_canvasSize = figure.canvasSize();
    if (m_canvasSize.width() <= 0 || m_canvasSize.height() <= 0)
    {
        m_canvasSize = renderBounds;
    }
    figure.resize(m_canvasSize);
    figure.updateFigure();
}

DesignViewImage::~DesignViewImage()
{
    if (RocketFigure* const figure = m_figure.data(); figure != nullptr)
    {
        figure->clearRelativeExtra();
        figure->clearAbsoluteExtra();
        figure->deleteLater();
    }
}

const RocketFigure& DesignViewImage::figure() const
{
    const RocketFigure* const figure = m_figure.data();
    QTROCKET_ASSERT(figure != nullptr);
    return *figure;
}

void DesignViewImage::render(QPaintDevice& device) const
{
    RocketFigure* const figure = m_figure.data();
    QTROCKET_ASSERT(figure != nullptr);
    // The overlay as over the 2D figure: the panel's RocketInfo is set to the 3D view while one
    // shows (its 3D text colour).
    const ScopedRocketInfoView twoD(*m_info, false);
    figure->render(&device, QPoint(), QRegion(), QWidget::RenderFlags());
}

QImage DesignViewImage::image() const
{
    if (m_canvasSize.isEmpty())
    {
        return {};
    }
    QImage image(m_canvasSize, QImage::Format_ARGB32);
    if (image.isNull())
    {
        return image;
    }
    image.setDevicePixelRatio(1.0);
    image.fill(Qt::transparent);
    render(image);
    return image;
}

}  // namespace QtRocket::Gui

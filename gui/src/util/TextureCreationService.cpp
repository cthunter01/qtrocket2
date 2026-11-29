#include "QtRocket/gui/util/TextureCreationService.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <limits>
#include <numbers>
#include <optional>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include <QBrush>
#include <QChar>
#include <QColor>
#include <QImage>
#include <QImageWriter>
#include <QLatin1Char>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QString>
#include <Qt>
#include <QtTypes>

#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/FinSet.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/SymmetricComponent.h"
#include "QtRocket/rocket/ThicknessRingComponent.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/MathUtil.h"
#include "QtRocket/util/Strings.h"

namespace QtRocket::Gui
{

namespace
{

using Texture = TextureCreationService::TextureGenerationResult;

/// The alpha of Java's default outline colour, new Color(0, 0, 0, 200).
constexpr int kDefaultOutlineAlpha = 200;
/// The automatic outline width per unit of scale (Java's 0.0005f, widened as Java widens it).
constexpr float kAutomaticOutlineWidth = 0.0005F;
/// The first and last of the combining diacritical marks (Java's \p{InCombiningDiacriticalMarks}).
constexpr char16_t kFirstCombiningMark = 0x0300;
constexpr char16_t kLastCombiningMark  = 0x036F;

/// Java's OutlineContext: the fin's outline, its frame and the stroke.
struct OutlineContext
{
    std::vector<Coordinate> points;
    double                  minX         = 0.0;
    double                  maxY         = 0.0;
    float                   widthPx      = 0.0F;
    QColor                  outlineColor = TextureCreationService::defaultOutlineColor();
};

/// A refusal of Java's (its English message, untranslated as in Java).
[[nodiscard]] std::unexpected<Error> refused(std::string message)
{
    return fail(ErrorCode::INVALID_ARGUMENT, std::move(message));
}

/// Java's drawOutline(): the outline stroked at twice its width, then the fin's inside cleared.
void drawOutline(QImage& image, const OutlineContext& outline, double scale)
{
    const float requestedWidth =
        outline.widthPx > 0.0F ? outline.widthPx
                               : static_cast<float>(MathUtil::javaMax(
                                     1.0, scale * static_cast<double>(kAutomaticOutlineWidth)));
    const float inflatedWidth = std::max(1.0F, requestedWidth * 2.0F);

    // Path2D.Double, whose fill rule is WIND_NON_ZERO.
    QPainterPath path;
    path.setFillRule(Qt::WindingFill);
    bool first = true;
    for (const Coordinate& point : outline.points)
    {
        const double x = (point.x - outline.minX) * scale;
        const double y = (outline.maxY - point.y) * scale;
        if (first)
        {
            path.moveTo(x, y);
            first = false;
        }
        else
        {
            path.lineTo(x, y);
        }
    }
    path.closeSubpath();

    // Java strokes on a layer of its own (KEY_ANTIALIASING off, STROKE_PURE) and draws the layer on
    // the blank image: on a blank image, the same pixels as stroking it there.
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing, false);
    QPen pen(outline.outlineColor);
    pen.setWidthF(static_cast<qreal>(inflatedWidth));
    pen.setCapStyle(Qt::FlatCap);
    pen.setJoinStyle(Qt::RoundJoin);
    painter.setPen(pen);
    painter.setBrush(Qt::NoBrush);
    painter.drawPath(path);
    // AlphaComposite.Clear and fill(path).
    painter.setCompositionMode(QPainter::CompositionMode_Clear);
    painter.fillPath(path, QBrush(Qt::black));
    painter.end();
}

/// QtRocket's refusal of a texture beyond kMaxPixels (see the class comment).
[[nodiscard]] std::unexpected<Error> tooLarge(std::int64_t width, std::int64_t height)
{
    //: QtRocket's own text: a texture of Create texture that would be too large refused
    const QString message = TextureCreationService::tr(
                                "The texture would be %1 x %2 pixels. QtRocket makes textures of "
                                "at most %3 pixels: choose a lower resolution.")
                                .arg(QString::number(width), QString::number(height),
                                     QString::number(TextureCreationService::kMaxPixels));
    return refused(QtStrings::toUtf8(message));
}

/// Java's renderBlankImage(): the transparent image of @p widthMeters by @p heightMeters at
/// @p dpi, with @p outline when there is one.
[[nodiscard]] Result<Texture> renderBlankImage(double widthMeters, double heightMeters, double dpi,
                                               const std::optional<OutlineContext>& outline)
{
    const double scale = dpi / TextureCreationService::kMetersPerInch;
    // Java: Math.max(1, (int) Math.round(metres * scale)); a size beyond the bound is refused
    // before Java's (int) narrowing could matter.
    const std::int64_t width = std::max<std::int64_t>(1, MathUtil::javaRound(widthMeters * scale));
    const std::int64_t height =
        std::max<std::int64_t>(1, MathUtil::javaRound(heightMeters * scale));
    if (width > TextureCreationService::kMaxPixels / height)
    {
        return tooLarge(width, height);
    }
    // BufferedImage.TYPE_INT_ARGB, every pixel 0 (transparent).
    QImage image(static_cast<int>(width), static_cast<int>(height), QImage::Format_ARGB32);
    if (image.isNull())
    {
        return refused("Computed image dimensions are invalid.");
    }
    image.fill(Qt::transparent);
    if (outline.has_value())
    {
        drawOutline(image, *outline, scale);
    }
    return Texture{.image        = std::move(image),
                   .widthMeters  = widthMeters,
                   .heightMeters = heightMeters,
                   .dpi          = dpi};
}

/// Java's generateForSymmetric().
[[nodiscard]] Result<Texture> generateForSymmetric(const SymmetricComponent& component,
                                                   bool insideSurface, double dpi)
{
    const double length = component.getLength();
    if (length <= 0.0)
    {
        return refused("Component length must be greater than zero to create a texture.");
    }
    double maxRadius = 0.0;
    for (int i = 0; i <= TextureCreationService::kSamplingSteps; ++i)
    {
        const double x      = length * static_cast<double>(i) /
                              static_cast<double>(TextureCreationService::kSamplingSteps);
        const double radius = insideSurface ? component.getInnerRadius(x) : component.getRadius(x);
        maxRadius           = MathUtil::javaMax(maxRadius, radius);
    }
    if (maxRadius <= 0.0)
    {
        return refused("Component radius must be greater than zero to create a texture.");
    }
    return renderBlankImage(2.0 * std::numbers::pi * maxRadius, length, dpi, std::nullopt);
}

/// Java's generateForRingComponent().
[[nodiscard]] Result<Texture> generateForRingComponent(const ThicknessRingComponent& component,
                                                       double                        dpi)
{
    const double length = component.getLength();
    if (length <= 0.0)
    {
        return refused("Component length must be greater than zero to create a texture.");
    }
    const double outerRadius = component.getOuterRadius();
    if (outerRadius <= 0.0)
    {
        return refused("Component outer radius must be greater than zero to create a texture.");
    }
    return renderBlankImage(2.0 * std::numbers::pi * outerRadius, length, dpi, std::nullopt);
}

/// Java's generateForFinSet().
[[nodiscard]] Result<Texture> generateForFinSet(const FinSet& finSet, double dpi,
                                                const TextureCreationService::Options& options)
{
    std::vector<Coordinate> points = finSet.getFinPoints();
    if (points.size() < 3)
    {
        return refused("Unable to determine fin geometry for texture creation.");
    }
    double minX = std::numeric_limits<double>::infinity();
    double maxX = -std::numeric_limits<double>::infinity();
    double minY = std::numeric_limits<double>::infinity();
    double maxY = -std::numeric_limits<double>::infinity();
    for (const Coordinate& point : points)
    {
        minX = MathUtil::javaMin(minX, point.x);
        maxX = MathUtil::javaMax(maxX, point.x);
        minY = MathUtil::javaMin(minY, point.y);
        maxY = MathUtil::javaMax(maxY, point.y);
    }
    const double widthMeters  = maxX - minX;
    const double heightMeters = maxY - minY;
    if (widthMeters <= 0.0 || heightMeters <= 0.0)
    {
        return refused("Fin geometry has zero extent, cannot create texture.");
    }

    std::optional<OutlineContext> outline;
    if (options.drawFinOutline && options.outlineWidthPx != 0.0F)
    {
        outline =
            OutlineContext{.points       = std::move(points),
                           .minX         = minX,
                           .maxY         = maxY,
                           .widthPx      = options.outlineWidthPx,
                           .outlineColor = options.outlineColor.isValid()
                                               ? options.outlineColor
                                               : TextureCreationService::defaultOutlineColor()};
    }
    Result<Texture> result = renderBlankImage(widthMeters, heightMeters, dpi, outline);
    if (!result.has_value())
    {
        return result;
    }
    // Java's mirrorHorizontally(), then rotateResult180(): exact moves of the pixels (Java's
    // translate and scale(-1, 1), and its rotate(PI), which AffineTransform makes an exact
    // quadrant rotation). QImage::mirrored() is Qt 6.8's (flipped() comes with 6.9).
    if (options.mirror)
    {
        result->image = std::move(result->image).mirrored(true, false);
    }
    result->image = std::move(result->image).mirrored(true, true);
    return result;
}

/// Whether @p ch is a to z or 0 to 9.
[[nodiscard]] bool isSlugCharacter(QChar ch) noexcept
{
    const char16_t code = ch.unicode();
    return (code >= u'a' && code <= u'z') || (code >= u'0' && code <= u'9');
}

}  // namespace

Result<TextureCreationService::TextureGenerationResult>
TextureCreationService::generateTextureImage(const RocketComponent& component, bool insideSurface,
                                             double dpi, const Options& options)
{
    // Java: dpi <= 0; a NaN too (see the class comment).
    if (std::isnan(dpi) || dpi <= 0.0)
    {
        return refused("DPI must be larger than zero.");
    }
    const ComponentKind kind = component.kind();
    if (isFinSet(kind))
    {
        return generateForFinSet(dynamic_cast<const FinSet&>(component), dpi, options);
    }
    if (isBodyComponent(kind))
    {
        return generateForSymmetric(dynamic_cast<const SymmetricComponent&>(component),
                                    insideSurface, dpi);
    }
    if (kind == ComponentKind::INNER_TUBE || kind == ComponentKind::TUBE_COUPLER)
    {
        return generateForRingComponent(dynamic_cast<const ThicknessRingComponent&>(component),
                                        dpi);
    }
    return refused("Component type " + std::string(className(kind)) +
                   " is not supported for automatic texture creation.");
}

Result<TextureCreationService::TextureGenerationResult>
TextureCreationService::generateTextureImage(const RocketComponent& component, bool insideSurface,
                                             double dpi)
{
    return generateTextureImage(component, insideSurface, dpi, Options{});
}

Result<void> TextureCreationService::writeTexture(const std::filesystem::path&   file,
                                                  const TextureGenerationResult& result)
{
    // Java: parent.mkdirs(), then ImageIO.write(image, "png", file).
    if (const std::filesystem::path parent = file.parent_path(); !parent.empty())
    {
        std::error_code error;
        std::filesystem::create_directories(parent, error);
        if (error)
        {
            return fail(ErrorCode::IO, error.message());
        }
    }
    QImageWriter writer(QtStrings::fromPath(file), "png");
    if (!writer.write(result.image))
    {
        return fail(ErrorCode::IO, QtStrings::toUtf8(writer.errorString()));
    }
    return {};
}

bool TextureCreationService::isComponentSupported(ComponentKind kind) noexcept
{
    // FinSet, SymmetricComponent (the nose cone, the transition, the body tube), InnerTube and
    // TubeCoupler.
    return isFinSet(kind) || isBodyComponent(kind) || kind == ComponentKind::INNER_TUBE ||
           kind == ComponentKind::TUBE_COUPLER;
}

QColor TextureCreationService::defaultOutlineColor()
{
    return {0, 0, 0, kDefaultOutlineAlpha};
}

QString TextureCreationService::slugifyFileName(const QString& value)
{
    // Normalizer.normalize(value, NFD).replaceAll("\\p{InCombiningDiacriticalMarks}+", "").
    const QString decomposed = value.normalized(QString::NormalizationForm_D);
    QString       stripped;
    stripped.reserve(decomposed.size());
    for (const QChar ch : decomposed)
    {
        if (ch.unicode() < kFirstCombiningMark || ch.unicode() > kLastCombiningMark)
        {
            stripped.append(ch);
        }
    }
    // toLowerCase(Locale.ROOT), then replaceAll("[^a-z0-9]+", "-") and replaceAll("^-+|-+$", "").
    const QString lower = stripped.toLower();
    QString       slug;
    slug.reserve(lower.size());
    bool inRun = false;
    for (const QChar ch : lower)
    {
        if (isSlugCharacter(ch))
        {
            slug.append(ch);
            inRun = false;
        }
        else if (!inRun)
        {
            slug.append(QLatin1Char('-'));
            inRun = true;
        }
    }
    qsizetype begin = 0;
    qsizetype end   = slug.size();
    while (begin < end && slug.at(begin) == QLatin1Char('-'))
    {
        ++begin;
    }
    while (end > begin && slug.at(end - 1) == QLatin1Char('-'))
    {
        --end;
    }
    return slug.mid(begin, end - begin);
}

QString TextureCreationService::defaultFileName(const RocketComponent& component)
{
    // Java: getName(), or getComponentName() when it is null or trims to nothing.
    std::string name = component.getName();
    if (Strings::trim(name).empty())
    {
        name = component.getComponentName();
    }
    const QString slug = slugifyFileName(QtStrings::fromUtf8(name));
    return slug.isEmpty() ? QStringLiteral("texture") : slug;
}

}  // namespace QtRocket::Gui

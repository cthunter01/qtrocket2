#pragma once

#include <cstdint>
#include <filesystem>

#include <QColor>
#include <QCoreApplication>
#include <QImage>
#include <QString>

#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{
class RocketComponent;
}  // namespace QtRocket

namespace QtRocket::Gui
{

/// OpenRocket's TextureCreationService (swing gui/util/TextureCreationService.java): the blank
/// texture image the Appearance tab's Create texture makes for a component (AppearancePanel.
/// handleCreateTexture(), configdialog/DecalFileActions::createTexture()), sized to the surface it
/// covers, with an outline guide for a fin set; and TextureCreationDialog's file name rules
/// (slugifyFileName(), defaultFileName()), which the tab applies to the dialog's answer.
///
/// The image (generateTextureImage()) is transparent ARGB (QImage::Format_ARGB32, Java's
/// TYPE_INT_ARGB) of round(metres * dpi / 0.0254) pixels a side, at least 1 (Java's Math.round,
/// MathUtil::javaRound()):
/// - a fin set (FinSet: the trapezoidal, elliptical and freeform ones): the bounding box of its
///   points (FinSet::getFinPoints()) wide and high, with the outline when asked (see Options), the
///   image mirrored left to right when asked (Java's mirrorHorizontally(), for the right side, the
///   inside), then turned by 180 degrees (rotateResult180()); every pixel moved exactly (QImage::
///   mirrored(): a mirrored image is the exact reflection of the other, as Java's);
/// - a SymmetricComponent (the body tube, the transition, the nose cone): 2 pi times its largest
///   radius among 129 samples along its length (getRadius(x), the inside's getInnerRadius(x)) wide
///   and its length high;
/// - an inner tube or a tube coupler (a ThicknessRingComponent): 2 pi times its outer radius wide
///   and its length high, for either side.
/// Other components are refused (isComponentSupported()). Refusals are a Result's Error with
/// Java's English messages, as Java's TextureGenerationException's (they are not in
/// messages.properties): "DPI must be larger than zero.", "Component length must be greater than
/// zero to create a texture.", "Component radius must be greater than zero to create a texture.",
/// "Component outer radius must be greater than zero to create a texture.", "Unable to determine
/// fin geometry for texture creation.", "Fin geometry has zero extent, cannot create texture.",
/// "Computed image dimensions are invalid." (here for an image Qt could not allocate) and
/// "Component type <Java's class name> is not supported for automatic texture creation.".
///
/// The outline is the fin's closed outline in image coordinates ((x - min x) * scale,
/// (max y - y) * scale, scale = dpi / 0.0254) stroked without antialiasing (Qt::FlatCap,
/// Qt::RoundJoin) at twice the width asked (at least 1 px), then the fin's inside cleared
/// (QPainter::CompositionMode_Clear, the winding rule of Java's Path2D): what is left is the outer
/// half of the stroke, the outline width asked. Java strokes on a layer of its own and draws that
/// layer on the blank image; here it is stroked on the blank image, the same pixels. Qt's
/// rasterizer is not Java's, so the pixels differ a little at the edges (the tests check Java's
/// relations: an outline has opaque pixels, a thicker one more, the mirror is exact, the colour is
/// the one asked).
///
/// Deviations from OpenRocket:
/// - A texture of more than kMaxPixels pixels (64 Mi, 256 MiB of ARGB, the most QtRocket's image
///   reader reads back: QImageReader::allocationLimit()'s default) is refused with QtRocket's
///   message ("The texture would be <w> x <h> pixels. QtRocket makes textures of at most <n>
///   pixels: choose a lower resolution."), which Create texture shows as its other refusals.
///   OpenRocket allocates any size: at 2000 DPI a body tube of 0.5 m by 50 mm would take 3.9 GB,
///   and its event thread either fails with an OutOfMemoryError or freezes while it writes the
///   PNG (an OpenRocket bug found while porting, which hangs: fixed). Java's (int) narrowing of a
///   size beyond 2^31 (which gives a 1-pixel side) cannot happen here.
/// - A resolution that is not a number is refused as one at or below zero; Java goes on with it
///   (a 1 x 1 image with an outline at NaN coordinates). The dialog gives none.
///
/// GUI thread only (QPainter on a QImage is fine elsewhere, but nothing needs it).
class TextureCreationService
{
    Q_DECLARE_TR_FUNCTIONS(TextureCreationService)

public:
    /// Java's METERS_PER_INCH.
    static constexpr double kMetersPerInch = 0.0254;
    /// Java's SAMPLING_STEPS: a symmetric component's radius is sampled at 129 places.
    static constexpr int kSamplingSteps = 128;
    /// The most pixels of a texture (see the class comment).
    static constexpr std::int64_t kMaxPixels = std::int64_t{64} * 1024 * 1024;

    /// The texture made, with the size it covers (Java's TextureGenerationResult).
    struct TextureGenerationResult
    {
        QImage image;
        double widthMeters  = 0.0;
        double heightMeters = 0.0;
        double dpi          = 0.0;
    };

    /// The outline of a fin set's texture, ignored for other components (the parameters of Java's
    /// longest generateTextureImage(); its shorter overloads are the defaults).
    struct Options
    {
        /// Whether to draw the outline (Java's drawFinOutline).
        bool drawFinOutline = true;
        /// Its width in pixels; 0 draws none, and a width below 0 (the default, -1) is
        /// max(1, scale * 0.0005) pixels (scale = dpi / 0.0254).
        float outlineWidthPx = -1.0F;
        /// Whether the image is mirrored left to right before it is turned (Java's
        /// mirrorVertically, for the right side of a fin set).
        bool mirror = false;
        /// Its colour; invalid (Java's null, and the shorter overloads') for black at alpha 200.
        QColor outlineColor{};
    };

    TextureCreationService() = delete;

    /// The texture of @p component's outside, or of its inside when @p insideSurface, at @p dpi
    /// dots per inch, with @p options' outline for a fin set (see the class comment).
    [[nodiscard]] static Result<TextureGenerationResult> generateTextureImage(
        const RocketComponent& component, bool insideSurface, double dpi, const Options& options);

    /// generateTextureImage() with the default Options (Java's shortest overload: the outline of
    /// the automatic width in black at alpha 200).
    [[nodiscard]] static Result<TextureGenerationResult> generateTextureImage(
        const RocketComponent& component, bool insideSurface, double dpi);

    /// Writes @p result's image to @p file as a PNG, making the directories it needs first (Java's
    /// writeTexture(): mkdirs() and ImageIO.write(.., "png", ..)). An IO error with the reason
    /// (the directory's error, or QImageWriter::errorString()) when it cannot.
    [[nodiscard]] static Result<void> writeTexture(const std::filesystem::path&   file,
                                                   const TextureGenerationResult& result);

    /// Whether a texture can be made for a component of @p kind (Java's isComponentSupported():
    /// a FinSet, a SymmetricComponent, an InnerTube or a TubeCoupler).
    [[nodiscard]] static bool isComponentSupported(ComponentKind kind) noexcept;

    /// The outline's colour of Java's shorter overloads and of a null colour: black at alpha 200.
    [[nodiscard]] static QColor defaultOutlineColor();

    /// TextureCreationDialog.slugifyFileName(): @p value decomposed (Unicode NFD), without the
    /// combining diacritical marks U+0300 to U+036F, in lower case, every run of characters other
    /// than a to z and 0 to 9 one '-', without a '-' at either end ("Body tube" gives "body-tube",
    /// "\u00c9tage 1" gives "etage-1", a name of no Latin letter or digit gives an empty text).
    [[nodiscard]] static QString slugifyFileName(const QString& value);

    /// TextureCreationDialog.defaultFileName(): the slug of @p component's name, of its component
    /// name when the name trims to nothing (Java's String.trim()), and "texture" when the slug is
    /// empty.
    [[nodiscard]] static QString defaultFileName(const RocketComponent& component);
};

}  // namespace QtRocket::Gui

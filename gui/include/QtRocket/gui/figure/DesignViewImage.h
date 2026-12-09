#pragma once

#include <cstddef>
#include <optional>
#include <string_view>
#include <vector>

#include <QImage>
#include <QPoint>
#include <QPointer>
#include <QSize>

#include "QtRocket/figure/FigureView.h"
#include "QtRocket/gui/figure/CGCaret.h"
#include "QtRocket/gui/figure/CPCaret.h"
#include "QtRocket/gui/figure/DesignViewType.h"
#include "QtRocket/util/Error.h"

class QPaintDevice;

namespace QtRocket
{
class Preferences;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class RocketFigure;
class RocketInfo;
class RocketPanel;

/// The image of the design view that OpenRocket's RocketPanel makes for the preview every .ork
/// save holds (BasicFrame.generatePreviewImage(), RocketPanel.createPreviewPng()) and for the
/// capture of the view (captureViewScreenshot()): capturePreviewImage(), create2DPreviewFigure(),
/// resolveRenderHeight() and scaleForPreview(), their 2D parts.
///
/// An object of the class is create2DPreviewFigure()'s figure: a new RocketFigure of the panel's
/// rocket (its selected configuration), a hidden child of the panel (Qt::WA_DontShowOnScreen,
/// never shown, so that it has the panel's font and palette), at the panel's dots per inch, in
/// the requested view at rotation 0, nothing selected, the carets drawn whatever "Show CG/CP"
/// says (setDrawCarets(true)), the CP and CG carets and the panel's information overlay
/// (DesignPhysics::info(): its flight block and warnings included) as its extras, no calipers;
/// its background the document's 2D background colour, else the application's default, else the
/// theme's (DesignViewColors, read when the object is made, as Java reads the preferences). It is
/// fitted to the bounds it is given ("fit" whatever the view's zoom) and sized to its canvas
/// (canvasSize(): the bounds, unless the content needs more), and rendered at a device pixel
/// ratio of 1 (image()). The object takes its extras back from the figure and deletes it (later)
/// when it is destroyed; it must not outlive the panel.
///
/// Deviation from OpenRocket: OpenRocket bug 90 is fixed. Java's preview and capture draw the
/// live view's carets, placed for the live view and its rotation (RocketPanel.updateExtras()),
/// while the image shows its own view at rotation 0: a save made while the back view shows has
/// no CG and CP in its side-view preview, and from the top view or a turned figure the CG is
/// misplaced. Here the carets are the image's own, placed for its view at rotation 0
/// (DesignPhysics::caretPositions() of the panel's numbers).
///
/// The information overlay is painted as over the 2D figure (render(): ScopedRocketInfoView, its
/// 2D text colour), also while the panel shows a 3D view, whose overlay paints the same RocketInfo
/// in the 3D text colour (Milestone 6 run 4), as Java's create2DPreviewFigure() does: it sets
/// extraText.set3DView(false) before the paint (RocketPanel.java:2244-2247). QtRocket puts the
/// RocketInfo's view back when the paint ends, which nothing shows: the 3D view's overlay shares
/// it here, where Java's HUD paints a RocketInfo of its own.
class DesignViewImage final
{
public:
    /// BasicFrame.PREVIEW_WIDTH, PREVIEW_MIN_HEIGHT and PREVIEW_MAX_HEIGHT: the size of the
    /// preview of every .ork save.
    static constexpr int kPreviewWidth     = 1000;
    static constexpr int kPreviewMinHeight = 600;
    static constexpr int kPreviewMaxHeight = 800;
    /// The height resolveRenderHeight() takes for a figure holder that has none (700).
    static constexpr int kUnlaidHeight = 700;

    /// resolveRenderHeight(): @p holderHeight (the height of the design view's figure holder, 0
    /// or less for a holder that is not laid out: kUnlaidHeight), at most @p maxHeight and at
    /// least @p minHeight (each when it is positive; the minimum wins), and at least 1.
    [[nodiscard]] static int renderHeight(int holderHeight, int minHeight, int maxHeight) noexcept;

    /// What scaleForPreview() makes of a source image, in Java's arithmetic: the source scaled
    /// to the target width keeping its aspect ratio (the height rounded as Math.round()), or to
    /// the maximum height when it would be taller (the width rounded), each at least 1 pixel;
    /// the canvas as wide as the larger of the target width and the scaled width, as high as the
    /// scaled height between the minimum and the maximum height (each when positive), with the
    /// scaled image centred in it (the offsets in integer division).
    struct PreviewLayout
    {
        /// The size of the scaled source.
        QSize scaled;
        /// The size of the image scaleForPreview() returns.
        QSize canvas;
        /// Where the scaled source lies in the canvas.
        QPoint offset;

        /// Whether the canvas is larger than the scaled source (a letterbox of the theme's
        /// background around it); otherwise the scaled source itself is the image.
        [[nodiscard]] bool isLetterboxed() const noexcept { return canvas != scaled; }
    };

    /// scaleForPreview()'s layout of a source of @p source pixels for @p targetWidth,
    /// @p minHeight and @p maxHeight (0 or less: no bound); nullopt when the source is returned
    /// as it is (an empty source, a target width that is not positive).
    [[nodiscard]] static std::optional<PreviewLayout> previewLayout(QSize source, int targetWidth,
                                                                    int minHeight,
                                                                    int maxHeight) noexcept;

    /// scaleForPreview(): @p source scaled and placed as previewLayout() says (smoothly, Java's
    /// bicubic interpolation; the source itself when it has the scaled size already), on a canvas
    /// of the theme's background (ThemeColors BACKGROUND: UITheme.Keys.BACKGROUND, not the
    /// document's colour) when it is letterboxed; @p source unchanged when previewLayout() gives
    /// nullopt. In ARGB32 at a device pixel ratio of 1.
    [[nodiscard]] static QImage scaleForPreview(const QImage& source, int targetWidth,
                                                int minHeight, int maxHeight);

    /// The view of the preview of a .ork save for the name @p name the preference
    /// FilePreviewViewType holds (BasicFrame.generatePreviewImage(): VIEW_TYPE.fromName(), the
    /// enum constant's name ignoring case, String.equalsIgnoreCase(), designViewTypeName(); the
    /// side view for a name it does not know and for "SEPARATOR"): "TopView", "SideView",
    /// "BackView", "Figure3D", "Unfinished" and "Finished". A 3D view's preview exists only while
    /// the window shows that 3D view (create3DPreviewFigure(): RocketPanel::capturePreviewImage()).
    [[nodiscard]] static DesignViewType previewViewTypeOf(std::string_view name);
    /// previewViewTypeOf() the preference FilePreviewViewType of @p preferences ("SideView" when
    /// it is not set; it has no page in the preferences, as in Java).
    [[nodiscard]] static DesignViewType filePreviewViewType(const Preferences& preferences);
    /// The 2D figure's view of previewViewTypeOf() @p name (figureViewOf()): nullopt for the 3D
    /// views' names ("Figure3D", "Unfinished", "Finished"), whose preview is not a 2D figure's.
    [[nodiscard]] static std::optional<FigureView> previewViewOf(std::string_view name);
    /// previewViewOf() the preference FilePreviewViewType of @p preferences ("SideView" when it
    /// is not set).
    [[nodiscard]] static std::optional<FigureView> filePreviewView(const Preferences& preferences);

    /// @p image as a PNG file's bytes (ImageIO.write(image, "png", ...): QImageWriter's PNG, with
    /// the alpha channel of an ARGB32 image); ErrorCode::IO with Qt's reason when Qt cannot
    /// encode it (a null image).
    [[nodiscard]] static Result<std::vector<std::byte>> pngBytes(const QImage& image);

    /// create2DPreviewFigure()'s rendering: an image of @p panel's design in @p view fitted to
    /// @p renderBounds (DesignViewImage(panel, view, renderBounds).image()), before
    /// scaleForPreview().
    [[nodiscard]] static QImage render2D(RocketPanel& panel, FigureView view, QSize renderBounds);

    /// The preview figure of @p panel in @p view, fitted to @p renderBounds and sized to its
    /// canvas (see the class comment).
    DesignViewImage(RocketPanel& panel, FigureView view, QSize renderBounds);
    /// Takes the extras back from the figure and deletes it (deleteLater()).
    ~DesignViewImage();
    DesignViewImage(const DesignViewImage&)            = delete;
    DesignViewImage& operator=(const DesignViewImage&) = delete;
    DesignViewImage(DesignViewImage&&)                 = delete;
    DesignViewImage& operator=(DesignViewImage&&)      = delete;

    /// The hidden figure.
    [[nodiscard]] const RocketFigure& figure() const;
    /// The figure's size: its canvas after the fit (the preferred size), or the render bounds
    /// when the canvas is empty.
    [[nodiscard]] QSize canvasSize() const noexcept { return m_canvasSize; }
    /// The image's own carets (OpenRocket bug 90), placed for its view at rotation 0; at NaN,
    /// not drawn, in the back view and where the panel's numbers have no CG or CP.
    [[nodiscard]] const CGCaret& cgCaret() const noexcept { return m_cgCaret; }
    [[nodiscard]] const CPCaret& cpCaret() const noexcept { return m_cpCaret; }

    /// Paints the figure onto @p device at its origin (QWidget::render(), without the window's
    /// background: the figure paints its own), its information overlay as over the 2D figure.
    void render(QPaintDevice& device) const;
    /// The figure as an ARGB32 image of canvasSize() at a device pixel ratio of 1 (Java's
    /// TYPE_INT_ARGB BufferedImage): every pixel painted, so opaque.
    [[nodiscard]] QImage image() const;

private:
    CGCaret                m_cgCaret{0.0, 0.0};
    CPCaret                m_cpCaret{0.0, 0.0};
    QPointer<RocketFigure> m_figure;
    /// The panel's information overlay (DesignPhysics::info()), one of the figure's extras.
    RocketInfo* m_info;
    QSize       m_canvasSize;
};

}  // namespace QtRocket::Gui

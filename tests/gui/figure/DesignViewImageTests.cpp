// The design view's image for a preview and a capture (DesignViewImage: OpenRocket's
// RocketPanel.resolveRenderHeight(), scaleForPreview(), create2DPreviewFigure() and
// VIEW_TYPE.fromName()), against the probe tools/openrocket-probes/design-view-image (its lines
// RENDERHEIGHT, SCALE, VIEWTYPE, CARETS and BACKGROUND), and what its figure paints (a
// RecordingPaintDevice: no pixels, as the image holds text). The panel's preview API is
// rocket_panel_preview_tests.cpp's.

#include "QtRocket/gui/figure/DesignViewImage.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <QApplication>
#include <QByteArray>
#include <QCheckBox>
#include <QColor>
#include <QCoreApplication>
#include <QEvent>
#include <QImage>
#include <QPoint>
#include <QPointF>
#include <QPointer>
#include <QRect>
#include <QRectF>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QTransform>
#include <Qt>
#include <QtContainerFwd>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "ImageReadback.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/gui/figure/Caret.h"
#include "QtRocket/gui/figure/DesignPhysics.h"
#include "QtRocket/gui/figure/DesignViewType.h"
#include "QtRocket/gui/figure/RocketFigure.h"
#include "QtRocket/gui/figure/RocketInfo.h"
#include "QtRocket/gui/figure/RocketPanel.h"
#include "QtRocket/gui/settings/GuiPreferenceKeys.h"
#include "QtRocket/gui/util/ThemeColors.h"
#include "QtRocket/preferences/DocumentPreferences.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/preferences/PreferenceKeys.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Error.h"
#include "figure/DesignPinSupport.h"
#include "figure/FigureElementTestSupport.h"
#include "figure/RecordingPaintDevice.h"

namespace QtRocket::Gui
{

namespace
{

using DesignViewImageTest = Gui::Test::GuiTest;
using Gui::Test::RecordedPaint;
using Gui::Test::RecordingPaintDevice;

/// A line RENDERHEIGHT of the probe: the holder's height (0: never laid out), the bounds and the
/// height.
struct RenderHeightCase
{
    int holder;
    int minHeight;
    int maxHeight;
    int height;
};

// The probe's RENDERHEIGHT lines (tools/openrocket-probes/design-view-image/expected.txt).
// NOLINTBEGIN(modernize-use-designated-initializers): a table printed by the Java probe
constexpr std::array<RenderHeightCase, 66> kRenderHeights{{
    {0, 600, 800, 700},    {0, 480, 720, 700},    {0, 0, 0, 700},       {0, 600, 0, 700},
    {0, 0, 800, 700},      {0, -5, -5, 700},      {1, 600, 800, 600},   {1, 480, 720, 480},
    {1, 0, 0, 1},          {1, 600, 0, 600},      {1, 0, 800, 1},       {1, -5, -5, 1},
    {280, 600, 800, 600},  {280, 480, 720, 480},  {280, 0, 0, 280},     {280, 600, 0, 600},
    {280, 0, 800, 280},    {280, -5, -5, 280},    {480, 600, 800, 600}, {480, 480, 720, 480},
    {480, 0, 0, 480},      {480, 600, 0, 600},    {480, 0, 800, 480},   {480, -5, -5, 480},
    {599, 600, 800, 600},  {599, 480, 720, 599},  {599, 0, 0, 599},     {599, 600, 0, 600},
    {599, 0, 800, 599},    {599, -5, -5, 599},    {600, 600, 800, 600}, {600, 480, 720, 600},
    {600, 0, 0, 600},      {600, 600, 0, 600},    {600, 0, 800, 600},   {600, -5, -5, 600},
    {700, 600, 800, 700},  {700, 480, 720, 700},  {700, 0, 0, 700},     {700, 600, 0, 700},
    {700, 0, 800, 700},    {700, -5, -5, 700},    {780, 600, 800, 780}, {780, 480, 720, 720},
    {780, 0, 0, 780},      {780, 600, 0, 780},    {780, 0, 800, 780},   {780, -5, -5, 780},
    {800, 600, 800, 800},  {800, 480, 720, 720},  {800, 0, 0, 800},     {800, 600, 0, 800},
    {800, 0, 800, 800},    {800, -5, -5, 800},    {801, 600, 800, 800}, {801, 480, 720, 720},
    {801, 0, 0, 801},      {801, 600, 0, 801},    {801, 0, 800, 800},   {801, -5, -5, 801},
    {1180, 600, 800, 800}, {1180, 480, 720, 720}, {1180, 0, 0, 1180},   {1180, 600, 0, 1180},
    {1180, 0, 800, 800},   {1180, -5, -5, 1180},
}};
// NOLINTEND(modernize-use-designated-initializers)

/// A line SCALE of the probe: the source, the bounds, the scaled source, the canvas and where the
/// scaled source lies in it (a canvas equal to the scaled source: "scaled image").
struct ScaleCase
{
    QSize  source;
    int    targetWidth{0};
    int    minHeight{0};
    int    maxHeight{0};
    QSize  scaled;
    QSize  canvas;
    QPoint offset;
};

// The probe's SCALE lines (tools/openrocket-probes/design-view-image/expected.txt).
// NOLINTBEGIN(modernize-use-designated-initializers): a table printed by the Java probe
constexpr std::array<ScaleCase, 65> kScales{{
    {{1000, 600}, 1000, 600, 800, {1000, 600}, {1000, 600}, {0, 0}},
    {{1000, 700}, 1000, 600, 800, {1000, 700}, {1000, 700}, {0, 0}},
    {{1000, 800}, 1000, 600, 800, {1000, 800}, {1000, 800}, {0, 0}},
    {{500, 300}, 1000, 600, 800, {1000, 600}, {1000, 600}, {0, 0}},
    {{500, 200}, 1000, 600, 800, {1000, 400}, {1000, 600}, {0, 100}},
    {{2000, 1000}, 1000, 600, 800, {1000, 500}, {1000, 600}, {0, 50}},
    {{1000, 2000}, 1000, 600, 800, {400, 800}, {1000, 800}, {300, 0}},
    {{300, 900}, 1000, 600, 800, {267, 800}, {1000, 800}, {366, 0}},
    {{1200, 500}, 1000, 600, 800, {1000, 417}, {1000, 600}, {0, 91}},
    {{999, 601}, 1000, 600, 800, {1000, 602}, {1000, 602}, {0, 0}},
    {{1, 1}, 1000, 600, 800, {800, 800}, {1000, 800}, {100, 0}},
    {{1001, 1}, 1000, 600, 800, {1000, 1}, {1000, 600}, {0, 299}},
    {{3000, 1}, 1000, 600, 800, {1000, 1}, {1000, 600}, {0, 299}},
    {{1000, 600}, 640, 480, 720, {640, 384}, {640, 480}, {0, 48}},
    {{1000, 700}, 640, 480, 720, {640, 448}, {640, 480}, {0, 16}},
    {{1000, 800}, 640, 480, 720, {640, 512}, {640, 512}, {0, 0}},
    {{500, 300}, 640, 480, 720, {640, 384}, {640, 480}, {0, 48}},
    {{500, 200}, 640, 480, 720, {640, 256}, {640, 480}, {0, 112}},
    {{2000, 1000}, 640, 480, 720, {640, 320}, {640, 480}, {0, 80}},
    {{1000, 2000}, 640, 480, 720, {360, 720}, {640, 720}, {140, 0}},
    {{300, 900}, 640, 480, 720, {240, 720}, {640, 720}, {200, 0}},
    {{1200, 500}, 640, 480, 720, {640, 267}, {640, 480}, {0, 106}},
    {{999, 601}, 640, 480, 720, {640, 385}, {640, 480}, {0, 47}},
    {{1, 1}, 640, 480, 720, {640, 640}, {640, 640}, {0, 0}},
    {{1001, 1}, 640, 480, 720, {640, 1}, {640, 480}, {0, 239}},
    {{3000, 1}, 640, 480, 720, {640, 1}, {640, 480}, {0, 239}},
    {{1000, 600}, 1000, 0, 0, {1000, 600}, {1000, 600}, {0, 0}},
    {{1000, 700}, 1000, 0, 0, {1000, 700}, {1000, 700}, {0, 0}},
    {{1000, 800}, 1000, 0, 0, {1000, 800}, {1000, 800}, {0, 0}},
    {{500, 300}, 1000, 0, 0, {1000, 600}, {1000, 600}, {0, 0}},
    {{500, 200}, 1000, 0, 0, {1000, 400}, {1000, 400}, {0, 0}},
    {{2000, 1000}, 1000, 0, 0, {1000, 500}, {1000, 500}, {0, 0}},
    {{1000, 2000}, 1000, 0, 0, {1000, 2000}, {1000, 2000}, {0, 0}},
    {{300, 900}, 1000, 0, 0, {1000, 3000}, {1000, 3000}, {0, 0}},
    {{1200, 500}, 1000, 0, 0, {1000, 417}, {1000, 417}, {0, 0}},
    {{999, 601}, 1000, 0, 0, {1000, 602}, {1000, 602}, {0, 0}},
    {{1, 1}, 1000, 0, 0, {1000, 1000}, {1000, 1000}, {0, 0}},
    {{1001, 1}, 1000, 0, 0, {1000, 1}, {1000, 1}, {0, 0}},
    {{3000, 1}, 1000, 0, 0, {1000, 1}, {1000, 1}, {0, 0}},
    {{1000, 600}, 1000, 600, 0, {1000, 600}, {1000, 600}, {0, 0}},
    {{1000, 700}, 1000, 600, 0, {1000, 700}, {1000, 700}, {0, 0}},
    {{1000, 800}, 1000, 600, 0, {1000, 800}, {1000, 800}, {0, 0}},
    {{500, 300}, 1000, 600, 0, {1000, 600}, {1000, 600}, {0, 0}},
    {{500, 200}, 1000, 600, 0, {1000, 400}, {1000, 600}, {0, 100}},
    {{2000, 1000}, 1000, 600, 0, {1000, 500}, {1000, 600}, {0, 50}},
    {{1000, 2000}, 1000, 600, 0, {1000, 2000}, {1000, 2000}, {0, 0}},
    {{300, 900}, 1000, 600, 0, {1000, 3000}, {1000, 3000}, {0, 0}},
    {{1200, 500}, 1000, 600, 0, {1000, 417}, {1000, 600}, {0, 91}},
    {{999, 601}, 1000, 600, 0, {1000, 602}, {1000, 602}, {0, 0}},
    {{1, 1}, 1000, 600, 0, {1000, 1000}, {1000, 1000}, {0, 0}},
    {{1001, 1}, 1000, 600, 0, {1000, 1}, {1000, 600}, {0, 299}},
    {{3000, 1}, 1000, 600, 0, {1000, 1}, {1000, 600}, {0, 299}},
    {{1000, 600}, 1000, 0, 800, {1000, 600}, {1000, 600}, {0, 0}},
    {{1000, 700}, 1000, 0, 800, {1000, 700}, {1000, 700}, {0, 0}},
    {{1000, 800}, 1000, 0, 800, {1000, 800}, {1000, 800}, {0, 0}},
    {{500, 300}, 1000, 0, 800, {1000, 600}, {1000, 600}, {0, 0}},
    {{500, 200}, 1000, 0, 800, {1000, 400}, {1000, 400}, {0, 0}},
    {{2000, 1000}, 1000, 0, 800, {1000, 500}, {1000, 500}, {0, 0}},
    {{1000, 2000}, 1000, 0, 800, {400, 800}, {1000, 800}, {300, 0}},
    {{300, 900}, 1000, 0, 800, {267, 800}, {1000, 800}, {366, 0}},
    {{1200, 500}, 1000, 0, 800, {1000, 417}, {1000, 417}, {0, 0}},
    {{999, 601}, 1000, 0, 800, {1000, 602}, {1000, 602}, {0, 0}},
    {{1, 1}, 1000, 0, 800, {800, 800}, {1000, 800}, {100, 0}},
    {{1001, 1}, 1000, 0, 800, {1000, 1}, {1000, 1}, {0, 0}},
    {{3000, 1}, 1000, 0, 800, {1000, 1}, {1000, 1}, {0, 0}},
}};
// NOLINTEND(modernize-use-designated-initializers)

/// The CARETS lines of the probe: OpenRocket's carets of "A simple model rocket" in the live
/// side view at rotation 0 and in the live top view at rotation 0, which are what the image of
/// that view at its rotation 0 must show (OpenRocket bug 90).
constexpr double kCpX     = 0.33055802703513604;
constexpr double kCpY     = 0.0;
constexpr double kCgX     = 0.259812312416435;
constexpr double kSideCgY = 9.52418032191465E-5;
constexpr double kTopCgY  = 3.279438278785266E-5;
/// QtRocket's CG and CP of the design against Java's: the last bits (plan risk 4), with an
/// absolute floor for the heights near 0.
constexpr double kCaretRelativeTolerance = 1e-9;
constexpr double kCaretAbsoluteTolerance = 1e-15;

/// A caret's coordinate near Java's.
void expectCaretNear(double actual, double expected, const char* what)
{
    EXPECT_NEAR(actual, expected,
                std::max(kCaretAbsoluteTolerance, std::abs(expected) * kCaretRelativeTolerance))
        << what;
}

constexpr std::string_view kSimpleRocket = "A simple model rocket.ork";

/// Delivers the posted events until the layouts and the figure are done.
void settle()
{
    constexpr int kPasses = 4;
    for (int pass = 0; pass < kPasses; ++pass)
    {
        QApplication::processEvents();
    }
}

/// "A simple model rocket" in a document and its design view, 1000 x 600 pixels and shown
/// unless @p shown is false.
struct ImagePanel
{
    explicit ImagePanel(bool shown = true)
      : design(QtRocket::Test::loadPinnedDesign("example", kSimpleRocket))
    {
        if (design.document == nullptr)
        {
            return;
        }
        panel = std::make_unique<RocketPanel>(*design.document, preferences, nullptr);
        if (shown)
        {
            panel->resize(1000, 600);
            panel->show();
            settle();
        }
    }
    ~ImagePanel() { QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete); }
    ImagePanel(const ImagePanel&)            = delete;
    ImagePanel& operator=(const ImagePanel&) = delete;
    ImagePanel(ImagePanel&&)                 = delete;
    ImagePanel& operator=(ImagePanel&&)      = delete;

    [[nodiscard]] bool isReady() const noexcept { return panel != nullptr; }

    InMemoryPreferences          preferences;
    QtRocket::Test::PinnedDesign design;
    std::unique_ptr<RocketPanel> panel;
};

/// What the image of @p panel in @p view at @p bounds paints.
[[nodiscard]] std::vector<RecordedPaint> paintedImage(RocketPanel& panel, FigureView view,
                                                      QSize bounds)
{
    const DesignViewImage image(panel, view, bounds);
    RecordingPaintDevice  device(image.canvasSize());
    image.render(device);
    return device.records();
}

/// The colour of the first thing painted: the background ScaleFigure fills.
[[nodiscard]] QColor backgroundOf(const std::vector<RecordedPaint>& records)
{
    if (records.empty() || records.front().kind != RecordedPaint::Kind::RECT)
    {
        ADD_FAILURE() << "the image does not start with its background";
        return {};
    }
    return records.front().brush.color();
}

/// The texts of @p records' TEXT records, in order, their runs joined.
[[nodiscard]] QStringList textsOf(const std::vector<RecordedPaint>& records)
{
    QStringList texts;
    for (const RecordedPaint& record : Gui::Test::joinTextRuns(records))
    {
        if (record.kind == RecordedPaint::Kind::TEXT)
        {
            texts.append(record.text);
        }
    }
    return texts;
}

/// The centres, in device pixels, of the filled paths of @p records in @p colour (the carets).
[[nodiscard]] std::vector<QPointF> caretCentres(const std::vector<RecordedPaint>& records,
                                                const QColor&                     colour)
{
    std::vector<QPointF> centres;
    for (const RecordedPaint& record : Gui::Test::pathFills(records))
    {
        if (record.brush.color() == colour)
        {
            centres.push_back(record.devicePath().boundingRect().center());
        }
    }
    return centres;
}

/// Whether one of @p centres lies within half a pixel of @p point.
[[nodiscard]] bool hasCentreAt(const std::vector<QPointF>& centres, QPointF point)
{
    constexpr double kHalfPixel = 0.5;
    return std::ranges::any_of(centres, [point](QPointF centre) {
        return std::abs(centre.x() - point.x()) <= kHalfPixel &&
               std::abs(centre.y() - point.y()) <= kHalfPixel;
    });
}

/// The carets of the image of @p panel in @p view: its own (cgCaret(), cpCaret()) and what it
/// paints, against @p cgY (Java's for that view at rotation 0), whatever the live view shows.
void expectImageCarets(RocketPanel& panel, FigureView view, double cgY)
{
    constexpr QSize       kBounds(1000, 700);
    const DesignViewImage image(panel, view, kBounds);
    expectCaretNear(image.cpCaret().x(), kCpX, "CP x");
    expectCaretNear(image.cpCaret().y(), kCpY, "CP y");
    expectCaretNear(image.cgCaret().x(), kCgX, "CG x");
    expectCaretNear(image.cgCaret().y(), cgY, "CG y");

    // The figure's carets land where its projection puts them; the overlay paints its own small
    // ones in its legend too.
    RecordingPaintDevice device(image.canvasSize());
    image.render(device);
    const QTransform& projection = image.figure().projection();
    EXPECT_TRUE(
        hasCentreAt(caretCentres(device.records(), ThemeColors::color(ThemeColors::Key::CG)),
                    projection.map(QPointF(image.cgCaret().x(), image.cgCaret().y()))));
    EXPECT_TRUE(
        hasCentreAt(caretCentres(device.records(), ThemeColors::color(ThemeColors::Key::CP)),
                    projection.map(QPointF(image.cpCaret().x(), image.cpCaret().y()))));
}

/// expectImageCarets() of the side and top images while @p panel shows each view turned by 1
/// radian.
void expectImageCaretsFromEveryLiveView(RocketPanel& panel)
{
    for (const FigureView live : kAllFigureViews)
    {
        panel.setViewType(live);
        panel.figure().setRotation(1.0);
        settle();
        SCOPED_TRACE(std::string(figureViewName(live)));
        expectImageCarets(panel, FigureView::SIDE, kSideCgY);
        expectImageCarets(panel, FigureView::TOP, kTopCgY);
    }
}

/// The number of caret fills in @p colour the overlay of @p panel paints alone, in an image of
/// @p size.
[[nodiscard]] std::size_t overlayCarets(const RocketPanel& panel, QSize size, const QColor& colour)
{
    const std::vector<RecordedPaint> records = Gui::Test::paintFigureElement(
        panel.physics().info(), QTransform(), QRect(QPoint(), size), 1.0, size);
    return caretCentres(records, colour).size();
}

// ------------------------------------------------------------------------------------ sizes

/// renderHeight() for every RENDERHEIGHT line of the probe.
void expectRenderHeights()
{
    for (const RenderHeightCase& line : kRenderHeights)
    {
        EXPECT_EQ(DesignViewImage::renderHeight(line.holder, line.minHeight, line.maxHeight),
                  line.height)
            << "holder " << line.holder << " (" << line.minHeight << ", " << line.maxHeight << ")";
    }
}

TEST_F(DesignViewImageTest, TheRenderHeightIsJavasForEveryHolderAndBound)
{
    // resolveRenderHeight(): 700 for a holder never laid out, the minimum winning over the
    // maximum, the negative bounds ignored, at least 1.
    expectRenderHeights();
    EXPECT_EQ(DesignViewImage::renderHeight(-3, 0, 0), DesignViewImage::kUnlaidHeight);
    EXPECT_EQ(DesignViewImage::renderHeight(500, 900, 800), 900);
}

/// previewLayout() for the SCALE line @p line of the probe.
void expectPreviewLayout(const ScaleCase& line)
{
    const std::string what =
        std::to_string(line.source.width()) + "x" + std::to_string(line.source.height()) + " to " +
        std::to_string(line.targetWidth) + " (" + std::to_string(line.minHeight) + ", " +
        std::to_string(line.maxHeight) + ")";
    const std::optional<DesignViewImage::PreviewLayout> found = DesignViewImage::previewLayout(
        line.source, line.targetWidth, line.minHeight, line.maxHeight);
    if (!found.has_value())
    {
        ADD_FAILURE() << "no layout for " << what;
        return;
    }
    const DesignViewImage::PreviewLayout layout = found.value_or(DesignViewImage::PreviewLayout{});
    EXPECT_EQ(layout.scaled, line.scaled) << what;
    EXPECT_EQ(layout.canvas, line.canvas) << what;
    EXPECT_EQ(layout.offset, line.offset) << what;
    EXPECT_EQ(layout.isLetterboxed(), line.canvas != line.scaled) << what;
}

/// previewLayout() for every SCALE line of the probe.
void expectPreviewLayouts()
{
    for (const ScaleCase& line : kScales)
    {
        expectPreviewLayout(line);
    }
}

TEST_F(DesignViewImageTest, ThePreviewLayoutIsJavasScaleForPreview)
{
    // scaleForPreview()'s arithmetic: Math.round() of the scaled sides, the integer offsets of
    // the letterbox, the scaled image itself when the canvas equals it.
    expectPreviewLayouts();
}

TEST_F(DesignViewImageTest, AnEmptySourceOrTargetIsLeftAsItIs)
{
    // scaleForPreview(): source null, empty, or a target width that is not positive.
    EXPECT_FALSE(DesignViewImage::previewLayout(QSize(0, 600), 1000, 600, 800).has_value());
    EXPECT_FALSE(DesignViewImage::previewLayout(QSize(1000, 0), 1000, 600, 800).has_value());
    EXPECT_FALSE(DesignViewImage::previewLayout(QSize(1000, 600), 0, 600, 800).has_value());
    EXPECT_FALSE(DesignViewImage::previewLayout(QSize(1000, 600), -1, 600, 800).has_value());

    QImage source(30, 20, QImage::Format_ARGB32);
    source.fill(Qt::darkGreen);
    EXPECT_EQ(DesignViewImage::scaleForPreview(source, 0, 600, 800).size(), QSize(30, 20));
    EXPECT_TRUE(DesignViewImage::scaleForPreview(QImage(), 1000, 600, 800).isNull());
}

TEST_F(DesignViewImageTest, ScaleForPreviewMakesTheImageOfTheLayout)
{
    // A source without text of the probe's sizes: the image has the layout's canvas, in ARGB32
    // at a device pixel ratio of 1; letterboxed or scaled alike.
    QImage source(500, 200, QImage::Format_RGB32);
    source.fill(Qt::darkGreen);
    const QImage letterboxed = DesignViewImage::scaleForPreview(source, 1000, 600, 800);
    EXPECT_EQ(letterboxed.size(), QSize(1000, 600));
    EXPECT_EQ(letterboxed.format(), QImage::Format_ARGB32);
    EXPECT_EQ(letterboxed.devicePixelRatio(), 1.0);

    const QImage scaled = DesignViewImage::scaleForPreview(source, 1000, 0, 800);
    EXPECT_EQ(scaled.size(), QSize(1000, 400));
    EXPECT_EQ(scaled.format(), QImage::Format_ARGB32);

    // The image of the target's size is the image itself, unscaled.
    QImage exact(1000, 700, QImage::Format_ARGB32);
    exact.fill(Qt::darkGreen);
    EXPECT_EQ(DesignViewImage::scaleForPreview(exact, 1000, 600, 800), exact);
}

// -------------------------------------------------------------------------------- the views

/// The VIEWTYPE lines of the probe: a name FilePreviewViewType may hold and the view of the
/// preview (nullopt: none).
struct ViewTypeCase
{
    std::string_view          name;
    std::optional<FigureView> view;
};

constexpr std::array<ViewTypeCase, 11> kViewTypes{{
    {.name = "SideView", .view = FigureView::SIDE},
    {.name = "sideview", .view = FigureView::SIDE},
    {.name = "SIDEVIEW", .view = FigureView::SIDE},
    {.name = "TopView", .view = FigureView::TOP},
    {.name = "BackView", .view = FigureView::BACK},
    {.name = "Figure3D", .view = std::nullopt},
    {.name = "Unfinished", .view = std::nullopt},
    {.name = "Finished", .view = std::nullopt},
    {.name = "SEPARATOR", .view = FigureView::SIDE},
    {.name = "", .view = FigureView::SIDE},
    {.name = "Side view", .view = FigureView::SIDE},
}};

void expectPreviewViews()
{
    for (const ViewTypeCase& line : kViewTypes)
    {
        EXPECT_EQ(DesignViewImage::previewViewOf(line.name), line.view) << line.name;
    }
}

TEST_F(DesignViewImageTest, ThePreviewsViewIsJavasFromName)
{
    // VIEW_TYPE.fromName(): the constants' names ignoring case, SEPARATOR skipped; null (an
    // unknown name) is the side view; the 3D views are no 2D figure's view (their preview is the
    // 3D view's, while it shows: ThePreviewsViewTypeIsJavasFromNameWithTheThreeDViews).
    expectPreviewViews();
    // String.equalsIgnoreCase() folds as Java's Character does: the long s is an s, so this is
    // "Finished", a 3D view (an unfolded comparison would give the side view of an unknown name).
    EXPECT_EQ(DesignViewImage::previewViewOf("Fini\u017Fhed"), std::nullopt);
    EXPECT_EQ(DesignViewImage::previewViewOf("BACKVIEW"), FigureView::BACK);
    EXPECT_EQ(DesignViewImage::previewViewOf("figure3d"), std::nullopt);
}

/// The VIEWTYPE lines of the probe, their "preview view" (what generatePreviewImage() asks
/// createPreviewPng() for: fromName(), or the side view for null).
struct ViewTypeNameCase
{
    std::string_view name;
    DesignViewType   type;
};

constexpr std::array<ViewTypeNameCase, 11> kViewTypeNames{{
    {.name = "SideView", .type = DesignViewType::SIDE_VIEW},
    {.name = "sideview", .type = DesignViewType::SIDE_VIEW},
    {.name = "SIDEVIEW", .type = DesignViewType::SIDE_VIEW},
    {.name = "TopView", .type = DesignViewType::TOP_VIEW},
    {.name = "BackView", .type = DesignViewType::BACK_VIEW},
    {.name = "Figure3D", .type = DesignViewType::FIGURE_3D},
    {.name = "Unfinished", .type = DesignViewType::UNFINISHED},
    {.name = "Finished", .type = DesignViewType::FINISHED},
    {.name = "SEPARATOR", .type = DesignViewType::SIDE_VIEW},
    {.name = "", .type = DesignViewType::SIDE_VIEW},
    {.name = "Side view", .type = DesignViewType::SIDE_VIEW},
}};

void expectPreviewViewTypes()
{
    for (const ViewTypeNameCase& line : kViewTypeNames)
    {
        EXPECT_EQ(DesignViewImage::previewViewTypeOf(line.name), line.type) << line.name;
    }
}

TEST_F(DesignViewImageTest, ThePreviewsViewTypeIsJavasFromNameWithTheThreeDViews)
{
    // The probe's VIEWTYPE lines with their 3D views (Milestone 6 run 4: "preview view=Figure3D"),
    // whose preview exists only while the window shows that view (RocketPanel's tests).
    expectPreviewViewTypes();
    EXPECT_EQ(DesignViewImage::previewViewTypeOf("Fini\u017Fhed"), DesignViewType::FINISHED);
    EXPECT_EQ(DesignViewImage::previewViewTypeOf("figure3d"), DesignViewType::FIGURE_3D);
    InMemoryPreferences preferences;
    EXPECT_EQ(DesignViewImage::filePreviewViewType(preferences), DesignViewType::SIDE_VIEW);
    preferences.putString(PreferenceKeys::kFilePreviewViewType, "UNFINISHED");
    EXPECT_EQ(DesignViewImage::filePreviewViewType(preferences), DesignViewType::UNFINISHED);
    preferences.putString(PreferenceKeys::kFilePreviewViewType, "nonsense");
    EXPECT_EQ(DesignViewImage::filePreviewViewType(preferences), DesignViewType::SIDE_VIEW);
}

TEST_F(DesignViewImageTest, TheFilePreviewViewIsThePreference)
{
    // generatePreviewImage(): FilePreviewViewType, "SideView" when it is not set.
    InMemoryPreferences preferences;
    EXPECT_EQ(DesignViewImage::filePreviewView(preferences), FigureView::SIDE);
    preferences.putString(PreferenceKeys::kFilePreviewViewType, "TopView");
    EXPECT_EQ(DesignViewImage::filePreviewView(preferences), FigureView::TOP);
    preferences.putString(PreferenceKeys::kFilePreviewViewType, "Finished");
    EXPECT_EQ(DesignViewImage::filePreviewView(preferences), std::nullopt);
    preferences.putString(PreferenceKeys::kFilePreviewViewType, "nonsense");
    EXPECT_EQ(DesignViewImage::filePreviewView(preferences), FigureView::SIDE);
}

// ------------------------------------------------------------------------------- the figure

TEST_F(DesignViewImageTest, TheFigureIsAHiddenChildFittedToTheBounds)
{
    // create2DPreviewFigure(): a new figure of the rocket in the view at rotation 0, fitted to
    // the bounds, its canvas the bounds; never shown, gone (later) with the object.
    const ImagePanel panel;
    ASSERT_TRUE(panel.isReady());
    panel.panel->figure().setRotation(1.0);
    QPointer<const RocketFigure> figure;
    {
        const DesignViewImage image(*panel.panel, FigureView::TOP, QSize(1000, 700));
        const RocketFigure&   shown = image.figure();
        figure                      = &shown;
        EXPECT_EQ(shown.parentWidget(), panel.panel.get());
        EXPECT_FALSE(shown.isVisible());
        EXPECT_TRUE(shown.testAttribute(Qt::WA_DontShowOnScreen));
        EXPECT_EQ(shown.view(), FigureView::TOP);
        EXPECT_EQ(shown.rotation(), 0.0);
        EXPECT_TRUE(shown.isDrawCarets());
        EXPECT_TRUE(shown.selection().empty());
        EXPECT_EQ(shown.figureDotsPerInch(), panel.panel->figure().figureDotsPerInch());
        EXPECT_EQ(image.canvasSize(), QSize(1000, 700));
        EXPECT_EQ(shown.size(), QSize(1000, 700));
        EXPECT_EQ(shown.visibleBounds(), QSize(1000, 700));
        const QImage pixels = image.image();
        EXPECT_EQ(pixels.size(), QSize(1000, 700));
        EXPECT_EQ(pixels.format(), QImage::Format_ARGB32);
        EXPECT_EQ(pixels.devicePixelRatio(), 1.0);
    }
    ASSERT_FALSE(figure.isNull());
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    EXPECT_TRUE(figure.isNull());
    // The live figure keeps its own view and rotation.
    EXPECT_EQ(panel.panel->figure().view(), FigureView::SIDE);
    EXPECT_EQ(panel.panel->figure().rotation(), 1.0);
}

TEST_F(DesignViewImageTest, AFigureOfAPanelNeverShownStaysHiddenWhenThePanelShows)
{
    // The figure is hidden explicitly: the panel shown after it was made does not show it.
    const ImagePanel panel(false);
    ASSERT_TRUE(panel.isReady());
    const DesignViewImage image(*panel.panel, FigureView::SIDE, QSize(640, 700));
    panel.panel->resize(1000, 600);
    panel.panel->show();
    settle();
    EXPECT_FALSE(image.figure().isVisible());
    EXPECT_EQ(image.canvasSize(), QSize(640, 700));
}

TEST_F(DesignViewImageTest, TheCaretsAreTheImagesOwnFromAnyLiveViewAndRotation)
{
    // OpenRocket bug 90: Java draws the live view's carets (the probe's CARETS lines: placed for
    // the live view and rotation, NaN in the back view). Here the side and top images have the
    // carets of their own view at rotation 0, whatever the view shows.
    const ImagePanel panel;
    ASSERT_TRUE(panel.isReady());
    expectImageCaretsFromEveryLiveView(*panel.panel);
}

TEST_F(DesignViewImageTest, TheBackViewHasNoCaretsButTheOverlays)
{
    // The back view draws no CG or CP (caretPositions(): NaN); only the overlay's legend has its
    // marks.
    const ImagePanel panel;
    ASSERT_TRUE(panel.isReady());
    const DesignViewImage image(*panel.panel, FigureView::BACK, QSize(1000, 700));
    EXPECT_TRUE(std::isnan(image.cgCaret().x()));
    EXPECT_TRUE(std::isnan(image.cpCaret().x()));
    const QColor         cg = ThemeColors::color(ThemeColors::Key::CG);
    const QColor         cp = ThemeColors::color(ThemeColors::Key::CP);
    RecordingPaintDevice device(image.canvasSize());
    image.render(device);
    EXPECT_EQ(caretCentres(device.records(), cg).size(),
              overlayCarets(*panel.panel, image.canvasSize(), cg));
    EXPECT_EQ(caretCentres(device.records(), cp).size(),
              overlayCarets(*panel.panel, image.canvasSize(), cp));

    // The side view has one CG and one CP more than its overlay.
    const DesignViewImage side(*panel.panel, FigureView::SIDE, QSize(1000, 700));
    RecordingPaintDevice  sideDevice(side.canvasSize());
    side.render(sideDevice);
    EXPECT_EQ(caretCentres(sideDevice.records(), cg).size(),
              overlayCarets(*panel.panel, side.canvasSize(), cg) + 1);
    EXPECT_EQ(caretCentres(sideDevice.records(), cp).size(),
              overlayCarets(*panel.panel, side.canvasSize(), cp) + 1);
}

TEST_F(DesignViewImageTest, TheCaretsAreDrawnWithShowCgCpOff)
{
    // VW V6, kept: the image draws its carets whatever "Show CG/CP" says (setDrawCarets(true)).
    const ImagePanel panel;
    ASSERT_TRUE(panel.isReady());
    panel.panel->showCgCpCheckBox().setChecked(false);
    settle();
    const QColor                     cg = ThemeColors::color(ThemeColors::Key::CG);
    const std::vector<RecordedPaint> records =
        paintedImage(*panel.panel, FigureView::SIDE, QSize(1000, 700));
    EXPECT_EQ(caretCentres(records, cg).size(),
              overlayCarets(*panel.panel, QSize(1000, 700), cg) + 1);
}

TEST_F(DesignViewImageTest, TheOverlayIsThePanels)
{
    // The panel's RocketInfo (extraText) over the image: the same texts as it paints alone at the
    // image's size, the design's name and its numbers among them.
    const ImagePanel panel;
    ASSERT_TRUE(panel.isReady());
    const QSize                      size(1000, 700);
    const std::vector<RecordedPaint> records  = paintedImage(*panel.panel, FigureView::SIDE, size);
    const QStringList                expected = textsOf(Gui::Test::paintFigureElement(
        panel.panel->physics().info(), QTransform(), QRect(QPoint(), size), 1.0, size));
    EXPECT_FALSE(expected.isEmpty());
    EXPECT_EQ(textsOf(records), expected);
    EXPECT_TRUE(expected.contains(QStringLiteral("A simple model rocket")));
}

/// The number of TEXT records of @p records painted in @p colour.
[[nodiscard]] std::ptrdiff_t textsIn(const std::vector<RecordedPaint>& records,
                                     const QColor&                     colour)
{
    return std::ranges::count_if(records, [&colour](const RecordedPaint& record) {
        return record.kind == RecordedPaint::Kind::TEXT && record.pen.color() == colour;
    });
}

TEST_F(DesignViewImageTest, TheOverlayIsPaintedAsOverTheTwoDFigureAlsoWhileAThreeDViewShows)
{
    // Milestone 6 run 4: the panel's RocketInfo is set to the 3D view while one shows (its 3D
    // text colour, for the 3D view's overlay); a 2D image made then paints it in its 2D text
    // colour, and leaves it set to the 3D view.
    const ImagePanel panel;
    ASSERT_TRUE(panel.isReady());
    RocketInfo& info = panel.panel->physics().info();
    info.setCustomTextColors(QColor(20, 40, 200), QColor(210, 30, 40));
    info.set3DView(true);
    const std::vector<RecordedPaint> records =
        paintedImage(*panel.panel, FigureView::SIDE, QSize(1000, 700));
    EXPECT_GT(textsIn(records, QColor(20, 40, 200)), 0);
    EXPECT_EQ(textsIn(records, QColor(210, 30, 40)), 0);
    EXPECT_TRUE(info.is3DView());
}

TEST_F(DesignViewImageTest, TheBackgroundIsTheDocumentsThenTheApplicationsThenTheThemes)
{
    // The probe's BACKGROUND lines: the theme's, the application default (255,0,0), the
    // document's (10,200,30) over it, read when the image is made (the panel was not told of the
    // application default), and the theme's again once both are cleared.
    ImagePanel panel;
    ASSERT_TRUE(panel.isReady());
    RocketPanel& rocketPanel = *panel.panel;
    const QSize  size(1000, 700);
    EXPECT_EQ(backgroundOf(paintedImage(rocketPanel, FigureView::SIDE, size)),
              ThemeColors::color(ThemeColors::Key::BACKGROUND));

    // The panel's preferences stand for the application's.
    InMemoryPreferences& preferences = panel.preferences;
    preferences.putString(GuiPreferenceKeys::kDefault2dBackgroundColor, "255,0,0");
    EXPECT_EQ(backgroundOf(paintedImage(rocketPanel, FigureView::SIDE, size)), QColor(255, 0, 0));

    DocumentPreferences& documentPreferences = panel.design.document->getDocumentPreferences();
    documentPreferences.putColor(DocumentPreferences::kPref2DBackgroundColor, Color(10, 200, 30));
    EXPECT_EQ(backgroundOf(paintedImage(rocketPanel, FigureView::TOP, size)), QColor(10, 200, 30));

    documentPreferences.putColor(DocumentPreferences::kPref2DBackgroundColor, std::nullopt);
    preferences.remove(GuiPreferenceKeys::kDefault2dBackgroundColor);
    EXPECT_EQ(backgroundOf(paintedImage(rocketPanel, FigureView::BACK, size)),
              ThemeColors::color(ThemeColors::Key::BACKGROUND));
}

TEST_F(DesignViewImageTest, TheBackgroundCoversTheWholeImage)
{
    // Every pixel is painted (Java: no transparent pixel): the background fills the canvas.
    const ImagePanel panel;
    ASSERT_TRUE(panel.isReady());
    const std::vector<RecordedPaint> records =
        paintedImage(*panel.panel, FigureView::SIDE, QSize(1000, 600));
    ASSERT_FALSE(records.empty());
    EXPECT_EQ(records.front().devicePath().boundingRect(), QRectF(0, 0, 1000, 600));
    EXPECT_EQ(backgroundOf(records).alpha(), 255);
}

TEST_F(DesignViewImageTest, PngBytesAreAPngOfTheImage)
{
    // ImageIO.write(image, "png", ...): a PNG Qt reads back at the image's size, with its alpha
    // channel (Java's TYPE_INT_ARGB).
    const ImagePanel panel;
    ASSERT_TRUE(panel.isReady());
    const QImage image =
        DesignViewImage::render2D(*panel.panel, FigureView::SIDE, QSize(1000, 700));
    const Result<std::vector<std::byte>> png = DesignViewImage::pngBytes(image);
    ASSERT_TRUE(png.has_value()) << png.error().toString();
    const Gui::Test::ImageReadback readback = Gui::Test::readImageBytes(*png);
    EXPECT_TRUE(readback.valid) << readback.error.toStdString();
    EXPECT_EQ(readback.format, QByteArray("png"));
    EXPECT_EQ(readback.size, QSize(1000, 700));
    EXPECT_TRUE(readback.image.hasAlphaChannel());

    // A null image is no PNG.
    const Result<std::vector<std::byte>> none = DesignViewImage::pngBytes(QImage());
    ASSERT_FALSE(none.has_value());
    EXPECT_EQ(none.error().code, ErrorCode::IO);
}

}  // namespace

}  // namespace QtRocket::Gui

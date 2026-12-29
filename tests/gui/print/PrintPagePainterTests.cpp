// The painter of the printed pages (print/PrintPagePainter): on a recording device, what stands
// where and under which clip, the icons, the pictures that are missing; and the PDF, read back.
// The pages of whole designs are compared in the area's golden suites. OpenRocket has no test of
// PrintController.

#include "QtRocket/gui/print/PrintPagePainter.h"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <QImage>
#include <QPainter>
#include <QPainterPath>
#include <QRectF>
#include <QSizeF>
#include <QString>
#include <QTransform>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/print/PdfFonts.h"
#include "QtRocket/gui/settings/SettingsPreferences.h"
#include "QtRocket/gui/util/ComponentIcons.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/ThemeColors.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/print/DesignReport.h"
#include "QtRocket/print/PaperSize.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/PrintSelection.h"
#include "QtRocket/print/PrintSettings.h"
#include "QtRocket/print/PrintableKind.h"
#include "QtRocket/print/ReportInputs.h"
#include "QtRocket/print/TemplatePrintPlan.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Geometry2D.h"
#include "ScopedApplicationPalette.h"
#include "TestTempDir.h"
#include "figure/RecordingPaintDevice.h"
#include "print/PaintedItems.h"
#include "print/PdfReadback.h"
#include "print/PrintPageChecks.h"
#include "print/PrintedDesignState.h"

namespace QtRocket::Gui
{

namespace
{

using PrintPagePainterTest = Gui::Test::GuiTest;
using Gui::Test::PdfReadback;
using Gui::Test::RecordedPaint;
using Gui::Test::ScopedApplicationPalette;
using Gui::Test::settledExample;

constexpr QSizeF kLetter(612, 792);

/// The plan of @p selection of @p design on Letter; null after a failure.
[[nodiscard]] std::unique_ptr<TemplatePrintPlan> planOf(const OpenRocketDocument& design,
                                                        const Preferences&        preferences,
                                                        const PrintSelection&     selection)
{
    const PdfFonts* const fonts = Gui::Test::printedFonts();
    if (fonts == nullptr)
    {
        return nullptr;
    }
    Result<TemplatePrintPlan> plan =
        TemplatePrintPlan::create(ReportInputs{.document    = design,
                                               .preferences = preferences,
                                               .measurer = fonts->measurer(PdfFonts::Face::SERIF)},
                                  selection, PrintSettings(PaperSize::LETTER));
    if (!plan.has_value())
    {
        ADD_FAILURE() << plan.error().toString();
        return nullptr;
    }
    return std::make_unique<TemplatePrintPlan>(std::move(*plan));
}

/// Every report but Monte Carlo's and every template of a design of one stage.
[[nodiscard]] PrintSelection wholeDesign()
{
    PrintSelection selection;
    selection.add(std::nullopt, PrintableKind::DESIGN_REPORT);
    selection.add(0, PrintableKind::PARTS_DETAIL);
    selection.add(0, PrintableKind::NOSE_CONE_TEMPLATE);
    selection.add(0, PrintableKind::FIN_TEMPLATE);
    selection.add(std::nullopt, PrintableKind::FIN_MARKING_GUIDE);
    return selection;
}

/// The light theme's picture of a large component icon.
[[nodiscard]] QImage lightIcon(ComponentKind kind)
{
    return QImage(ComponentIcons::resourcePath(
        ComponentIcons::iconName(kind, ThemeColors::Theme::LIGHT), true));
}

/// What @p items are painted as, by a painter without pictures.
[[nodiscard]] std::vector<RecordedPaint> painted(const PdfFonts&               fonts,
                                                 const std::vector<PrintItem>& items)
{
    return Gui::Test::paintedOn(
        kLetter, [&](QPainter& painter) { PrintPagePainter(fonts).paintItems(painter, items); });
}

TEST_F(PrintPagePainterTest, AnIconIsTheLightThemesFileInItsBoxWithoutLoss)
{
    // OpenRocket bug 235: the light theme's icon, whatever theme the program shows.
    const PdfFonts* const fonts = Gui::Test::printedFonts();
    ASSERT_NE(fonts, nullptr);
    const ScopedApplicationPalette   dark(ScopedApplicationPalette::dark());
    const Rectangle2D                box{.x = 10, .y = 20, .width = 28.8, .height = 28.8};
    const std::vector<RecordedPaint> records =
        painted(*fonts, {PrintItem::icon(box, ComponentKind::PARACHUTE)});
    ASSERT_EQ(records.size(), 1U);
    const RecordedPaint& record = records.front();
    EXPECT_EQ(record.kind, RecordedPaint::Kind::IMAGE);
    EXPECT_EQ(record.devicePath().boundingRect(), QRectF(10, 20, 28.8, 28.8));
    EXPECT_TRUE(record.losslessImages);
    ASSERT_FALSE(record.image.isNull());
    EXPECT_EQ(record.image, lightIcon(ComponentKind::PARACHUTE));
    EXPECT_NE(
        record.image,
        QImage(ComponentIcons::resourcePath(
            ComponentIcons::iconName(ComponentKind::PARACHUTE, ThemeColors::Theme::DARK), true)));
}

TEST_F(PrintPagePainterTest, TheItemsAreDrawnInTheirOrder)
{
    const PdfFonts* const fonts = Gui::Test::printedFonts();
    ASSERT_NE(fonts, nullptr);
    const std::vector<RecordedPaint> records =
        painted(*fonts, {PrintItem::reportText("before", {10, 10}, 8, false, Color::black(), 30),
                         PrintItem::icon({.x = 10, .y = 20, .width = 28.8, .height = 28.8},
                                         ComponentKind::BODY_TUBE),
                         PrintItem::reportText("after", {10, 60}, 8, false, Color::black(), 30)});
    ASSERT_EQ(records.size(), 3U);
    EXPECT_EQ(records.at(0).text, QStringLiteral("before"));
    EXPECT_EQ(records.at(1).kind, RecordedPaint::Kind::IMAGE);
    EXPECT_EQ(records.at(2).text, QStringLiteral("after"));
    // The icon's hint is not left on.
    EXPECT_FALSE(records.at(2).losslessImages);
}

TEST_F(PrintPagePainterTest, AReferenceWithoutItsPictureIsABug)
{
    const PdfFonts* const fonts = Gui::Test::printedFonts();
    ASSERT_NE(fonts, nullptr);
    const Rectangle2D box{.x = 0, .y = 0, .width = 100, .height = 50};
    EXPECT_THROW(
        static_cast<void>(painted(*fonts, {PrintItem::box(PrintItem::Kind::FIGURE, box,
                                                          DesignReport::kFigureReference)})),
        BugError);
    EXPECT_THROW(
        static_cast<void>(painted(*fonts, {PrintItem::box(PrintItem::Kind::CHART, box, 0)})),
        BugError);
    // The rocket itself has no icon.
    EXPECT_THROW(static_cast<void>(painted(*fonts, {PrintItem::icon(box, ComponentKind::ROCKET)})),
                 BugError);
}

/// The clip of the first part of @p page; nothing when it has none.
[[nodiscard]] std::optional<QRectF> cropOf(const TemplatePrintPlan::Page& page)
{
    if (page.placements.empty())
    {
        return std::nullopt;
    }
    const auto clip = TemplatePrintPlan::clipOf(page.placements.front());
    if (!clip.has_value())
    {
        return std::nullopt;
    }
    return QRectF(clip->x, clip->y, clip->width, clip->height);
}

/// What @p page is painted as by a painter that has the clip @p own, and keeps it.
[[nodiscard]] std::vector<RecordedPaint> paintedUnder(const QRectF&                  own,
                                                      const PrintPagePainter&        painter,
                                                      const TemplatePrintPlan&       plan,
                                                      const TemplatePrintPlan::Page& page)
{
    return Gui::Test::paintedOn(kLetter, [&](QPainter& device) {
        device.setClipRect(own);
        painter.paintPage(device, plan, page);
        EXPECT_EQ(device.clipPath().boundingRect(), own);
    });
}

/// Whether every one of @p records has the clip @p clip.
[[nodiscard]] bool haveClip(const std::vector<RecordedPaint>& records, const QRectF& clip)
{
    return !records.empty() && std::ranges::all_of(records, [&](const RecordedPaint& record) {
        return record.clip.has_value() && record.clip->boundingRect() == clip;
    });
}

TEST_F(PrintPagePainterTest, ATilesClipCutsTheCallersAndEndsWithTheTile)
{
    // "Chute release": a fin template too large for a page is tiled. The caller's own clip (a
    // preview's) stays, and the page's other parts are drawn under it alone.
    const std::unique_ptr<OpenRocketDocument> design = settledExample("Chute release.ork");
    ASSERT_NE(design, nullptr);
    const PdfFonts* const fonts = Gui::Test::printedFonts();
    ASSERT_NE(fonts, nullptr);
    const InMemoryPreferences                preferences;
    const std::unique_ptr<TemplatePrintPlan> plan = planOf(*design, preferences, wholeDesign());
    ASSERT_NE(plan, nullptr);
    const QRectF half(0, 0, 612, 396);
    int          tiles = 0;
    for (const TemplatePrintPlan::Page* const page : plan->getPages())
    {
        const std::optional<QRectF> crop = cropOf(*page);
        if (!crop.has_value())
        {
            continue;
        }
        ++tiles;
        const std::vector<RecordedPaint> records =
            paintedUnder(half, PrintPagePainter(*fonts), *plan, *page);
        EXPECT_TRUE(haveClip(records, half.intersected(*crop)));
    }
    EXPECT_GT(tiles, 1);
}

TEST_F(PrintPagePainterTest, APaintersTransformScalesThePage)
{
    // A preview at twice the size: every record stands where the page's stands, twice as far.
    const std::unique_ptr<OpenRocketDocument> design = settledExample("A simple model rocket.ork");
    ASSERT_NE(design, nullptr);
    const PdfFonts* const fonts = Gui::Test::printedFonts();
    ASSERT_NE(fonts, nullptr);
    const InMemoryPreferences                preferences;
    const std::unique_ptr<TemplatePrintPlan> plan = planOf(*design, preferences, wholeDesign());
    ASSERT_NE(plan, nullptr);
    const PrintPagePainter painter(
        *fonts, PrintPagePainter::picturesOf(*plan, design->getRocket(), preferences));
    const std::vector<std::vector<RecordedPaint>> pages = Gui::Test::paintedPages(*plan, painter);
    const QTransform                              twice = QTransform::fromScale(2, 2);
    std::vector<std::string>                      differences;
    for (std::size_t index = 0; index < pages.size(); ++index)
    {
        const std::vector<RecordedPaint> scaled =
            Gui::Test::paintedOn(kLetter * 2, [&](QPainter& device) {
                device.setWorldTransform(twice);
                painter.paintPage(device, *plan, *plan->getPages().at(index));
            });
        differences.push_back(Gui::Test::movedRecordDifference(scaled, pages.at(index), twice));
    }
    EXPECT_GT(differences.size(), 3U);
    EXPECT_EQ(differences, std::vector<std::string>(differences.size()));
}

TEST_F(PrintPagePainterTest, ThePdfHasThePlansPagesAndTitle)
{
    const std::unique_ptr<OpenRocketDocument> design = settledExample("A simple model rocket.ork");
    ASSERT_NE(design, nullptr);
    const PdfFonts* const fonts = Gui::Test::printedFonts();
    ASSERT_NE(fonts, nullptr);
    const InMemoryPreferences                preferences;
    const std::unique_ptr<TemplatePrintPlan> plan = planOf(*design, preferences, wholeDesign());
    ASSERT_NE(plan, nullptr);
    const PrintPagePainter painter(
        *fonts, PrintPagePainter::picturesOf(*plan, design->getRocket(), preferences));
    const Result<std::vector<std::byte>> pdf = painter.toPdf(*plan, QStringLiteral("A \u03c3"));
    ASSERT_TRUE(pdf.has_value()) << pdf.error().toString();
    const Result<PdfReadback> read = PdfReadback::read(*pdf);
    ASSERT_TRUE(read.has_value()) << read.error().toString();
    EXPECT_EQ(static_cast<std::size_t>(read->pageCount()), plan->getPages().size());
    EXPECT_GT(read->pageCount(), 3);
    EXPECT_EQ(read->title(), QStringLiteral("A \u03c3"));
    // The icons alone, one picture of each kind of component however often it is shown.
    std::vector<QImage> icons;
    for (const std::vector<RecordedPaint>& page : Gui::Test::paintedPages(*plan, painter))
    {
        for (const RecordedPaint& record : page)
        {
            if (record.kind == RecordedPaint::Kind::IMAGE &&
                std::ranges::find(icons, record.image) == icons.end())
            {
                icons.push_back(record.image);
            }
        }
    }
    EXPECT_GT(icons.size(), 3U);
    EXPECT_EQ(static_cast<std::size_t>(read->imageCount()), icons.size());
}

TEST_F(PrintPagePainterTest, APlanWithoutAPageGivesABlankOne)
{
    const std::unique_ptr<OpenRocketDocument> design = settledExample("A simple model rocket.ork");
    ASSERT_NE(design, nullptr);
    const PdfFonts* const fonts = Gui::Test::printedFonts();
    ASSERT_NE(fonts, nullptr);
    const InMemoryPreferences                preferences;
    const std::unique_ptr<TemplatePrintPlan> plan = planOf(*design, preferences, PrintSelection{});
    ASSERT_NE(plan, nullptr);
    ASSERT_TRUE(plan->getPages().empty());
    const Result<std::vector<std::byte>> pdf =
        PrintPagePainter(*fonts).toPdf(*plan, QStringLiteral("Nothing"));
    ASSERT_TRUE(pdf.has_value()) << pdf.error().toString();
    const Result<PdfReadback> read = PdfReadback::read(*pdf);
    ASSERT_TRUE(read.has_value()) << read.error().toString();
    EXPECT_EQ(read->pageCount(), 1);
    EXPECT_EQ(read->imageCount(), 0);
}

TEST_F(PrintPagePainterTest, ThePagesAreTheSameUnderADarkTheme)
{
    // OpenRocket bug 235, for the whole print, with the program's preferences.
    const std::unique_ptr<OpenRocketDocument> design = settledExample("A simple model rocket.ork");
    ASSERT_NE(design, nullptr);
    const PdfFonts* const fonts = Gui::Test::printedFonts();
    ASSERT_NE(fonts, nullptr);
    const QtRocket::Test::TempDir directory;
    const SettingsPreferences     preferences(QtStrings::fromPath(directory.resolve("prefs.ini")));
    const std::unique_ptr<TemplatePrintPlan> plan = planOf(*design, preferences, wholeDesign());
    ASSERT_NE(plan, nullptr);
    const PrintPagePainter painter(
        *fonts, PrintPagePainter::picturesOf(*plan, design->getRocket(), preferences));
    std::vector<std::vector<RecordedPaint>> light;
    {
        const ScopedApplicationPalette palette(ScopedApplicationPalette::light());
        light = Gui::Test::paintedPages(*plan, painter);
    }
    const ScopedApplicationPalette                palette(ScopedApplicationPalette::dark());
    const std::vector<std::vector<RecordedPaint>> dark = Gui::Test::paintedPages(*plan, painter);
    ASSERT_EQ(dark.size(), light.size());
    for (std::size_t page = 0; page < dark.size(); ++page)
    {
        EXPECT_EQ(Gui::Test::firstRecordDifference(dark.at(page), light.at(page)), std::string{})
            << page;
    }
}

TEST_F(PrintPagePainterTest, PrintingLeavesTheDesignAsItWas)
{
    // A design with an edit after its simulations ran, which OpenRocket's print marks outdated.
    const std::unique_ptr<OpenRocketDocument> design = settledExample("A simple model rocket.ork");
    ASSERT_NE(design, nullptr);
    QtRocket::Test::editAPart(*design);
    const InMemoryPreferences preferences;
    EXPECT_TRUE(
        QtRocket::Test::leavesTheDesignAsItWas(*design, [&]() -> Result<std::vector<std::byte>> {
            const PdfFonts* const                    fonts = Gui::Test::printedFonts();
            const std::unique_ptr<TemplatePrintPlan> plan =
                planOf(*design, preferences, wholeDesign());
            if (fonts == nullptr || plan == nullptr)
            {
                return fail(ErrorCode::INVALID_ARGUMENT, "no plan");
            }
            return PrintPagePainter(*fonts, PrintPagePainter::picturesOf(*plan, design->getRocket(),
                                                                         preferences))
                .toPdf(*plan, QStringLiteral("A simple model rocket"));
        }));
    EXPECT_TRUE(QtRocket::Test::storesAnOldStatus(*design));
}

}  // namespace

}  // namespace QtRocket::Gui

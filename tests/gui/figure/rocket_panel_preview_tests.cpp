// The design view's preview and capture images (RocketPanel's capturePreviewImage(),
// createPreviewPng(), attachPreviewToDocument(), createFilePreviewPng() and captureViewImage()),
// against the probe tools/openrocket-probes/design-view-image (its lines PREVIEW, SIZE and
// VIEWTYPE: sizes only, as the images hold text), and the port of OpenRocket's
// PreviewPersistenceTest.previewGeneratedThroughRocketPanelIsPersisted. The image itself is
// DesignViewImageTests'.

#include <array>
#include <cstddef>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <QApplication>
#include <QByteArray>
#include <QCoreApplication>
#include <QEvent>
#include <QImage>
#include <QSize>
#include <QStackedWidget>
#include <QString>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "ImageReadback.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/document/StorageOptions.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/file/GeneralRocketSaver.h"
#include "QtRocket/file/ZipArchive.h"
#include "QtRocket/gui/figure/DesignViewImage.h"
#include "QtRocket/gui/figure/RocketPanel.h"
#include "QtRocket/gui/figure/ScaleScrollArea.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/preferences/PreferenceKeys.h"
#include "QtRocket/util/Error.h"
#include "SavedPreviewChecks.h"
#include "TestTempDir.h"
#include "figure/DesignPinSupport.h"

namespace QtRocket::Gui
{

namespace
{

using RocketPanelPreviewTest = Gui::Test::GuiTest;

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

/// "A simple model rocket" in a document and its design view, 1000 x 600 pixels and shown unless
/// @p shown is false (a panel never laid out, as the probe's PREVIEW lines).
struct PreviewPanel
{
    explicit PreviewPanel(bool shown)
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
    ~PreviewPanel() { QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete); }
    PreviewPanel(const PreviewPanel&)            = delete;
    PreviewPanel& operator=(const PreviewPanel&) = delete;
    PreviewPanel(PreviewPanel&&)                 = delete;
    PreviewPanel& operator=(PreviewPanel&&)      = delete;

    [[nodiscard]] bool isReady() const noexcept { return panel != nullptr; }

    InMemoryPreferences          preferences;
    QtRocket::Test::PinnedDesign design;
    std::unique_ptr<RocketPanel> panel;
};

/// The size of the PNG @p png, after checking that Qt reads it as one.
[[nodiscard]] QSize pngSizeOf(std::span<const std::byte> png)
{
    const Gui::Test::ImageReadback readback = Gui::Test::readImageBytes(png);
    EXPECT_TRUE(readback.valid) << readback.error.toStdString();
    EXPECT_EQ(readback.format, QByteArray("png"));
    return readback.size;
}

/// The size of the PNG @p png, an invalid size (and a failure) when it is none.
[[nodiscard]] QSize pngSize(const std::optional<std::vector<std::byte>>& png)
{
    if (!png.has_value())
    {
        ADD_FAILURE() << "no PNG";
        return {};
    }
    return pngSizeOf(*png);
}

/// A line SIZE of the probe: the figure holder's size set directly, the preview's and the
/// capture's sizes.
struct SizeCase
{
    QSize holder;
    QSize preview;
};

constexpr std::array<SizeCase, 9> kSizes{{
    {.holder = {922, 280}, .preview = {1000, 600}},
    {.holder = {922, 480}, .preview = {1000, 600}},
    {.holder = {1122, 780}, .preview = {1000, 780}},
    {.holder = {722, 1180}, .preview = {1000, 800}},
    {.holder = {1522, 880}, .preview = {1000, 800}},
    {.holder = {300, 100}, .preview = {1000, 600}},
    {.holder = {1000, 600}, .preview = {1000, 600}},
    {.holder = {1000, 800}, .preview = {1000, 800}},
    {.holder = {1000, 801}, .preview = {1000, 800}},
}};

/// For each SIZE line, the preview and the capture of @p panel with its figure holder resized to
/// the line's holder size right before each (the probe sets the holder's size directly; a
/// preview's hidden figure lets the panel lay its children out again).
void expectSizes(RocketPanel& panel)
{
    for (const SizeCase& line : kSizes)
    {
        SCOPED_TRACE(std::to_string(line.holder.width()) + "x" +
                     std::to_string(line.holder.height()));
        panel.figureHolder().resize(line.holder);
        EXPECT_EQ(panel.captureViewImage().size(), line.holder);
        panel.figureHolder().resize(line.holder);
        EXPECT_EQ(pngSize(panel.createPreviewPng(FigureView::SIDE, DesignViewImage::kPreviewWidth,
                                                 DesignViewImage::kPreviewMinHeight,
                                                 DesignViewImage::kPreviewMaxHeight)),
                  line.preview);
    }
}

TEST_F(RocketPanelPreviewTest, APanelNeverShownGivesPreviewsSevenHundredPixelsHigh)
{
    // The probe's PREVIEW lines: a holder never laid out counts as 700 pixels, for each 2D view;
    // Java's test call (640, 480, 720) gives 640 x 700.
    const PreviewPanel panel(false);
    ASSERT_TRUE(panel.isReady());
    for (const FigureView view : kAllFigureViews)
    {
        EXPECT_EQ(pngSize(panel.panel->createPreviewPng(view, 1000, 600, 800)), QSize(1000, 700))
            << figureViewName(view);
    }
    EXPECT_EQ(pngSize(panel.panel->createPreviewPng(FigureView::SIDE, 640, 480, 720)),
              QSize(640, 700));
    EXPECT_EQ(panel.panel->capturePreviewImage(FigureView::SIDE, 640, 480, 720).size(),
              QSize(640, 700));
}

TEST_F(RocketPanelPreviewTest, PreviewsAndCapturesFollowTheFigureHolder)
{
    // The probe's SIZE lines: the preview 1000 wide, the holder's height between 600 and 800;
    // the capture the holder's size.
    const PreviewPanel panel(true);
    ASSERT_TRUE(panel.isReady());
    expectSizes(*panel.panel);
}

TEST_F(RocketPanelPreviewTest, TheCaptureIsTheViewShownAtTheScrollAreasSize)
{
    // captureViewScreenshot(): the holder's size as laid out, whatever view and zoom it shows.
    const PreviewPanel panel(true);
    ASSERT_TRUE(panel.isReady());
    const QSize holder = panel.panel->scrollArea().size();
    EXPECT_EQ(panel.panel->captureViewImage().size(), holder);
    panel.panel->setViewType(FigureView::BACK);
    settle();
    const QImage back = panel.panel->captureViewImage();
    EXPECT_EQ(back.size(), holder);
    EXPECT_EQ(back.devicePixelRatio(), 1.0);
}

TEST_F(RocketPanelPreviewTest, TheFilePreviewIsTheViewOfThePreference)
{
    // generatePreviewImage(): FilePreviewViewType (the side view when unset or unknown) at 1000 x
    // 600..800; none for a 3D view's name while that 3D view does not show (here a panel that
    // offers none; the preview of a 3D view that shows: rocket_panel_3d_views_tests.cpp).
    PreviewPanel panel(false);
    ASSERT_TRUE(panel.isReady());
    EXPECT_EQ(pngSize(panel.panel->createFilePreviewPng()), QSize(1000, 700));
    panel.preferences.putString(PreferenceKeys::kFilePreviewViewType, "backview");
    EXPECT_EQ(pngSize(panel.panel->createFilePreviewPng()), QSize(1000, 700));
    for (const std::string_view name : {"Figure3D", "Unfinished", "Finished"})
    {
        panel.preferences.putString(PreferenceKeys::kFilePreviewViewType, name);
        EXPECT_FALSE(panel.panel->createFilePreviewPng().has_value()) << name;
    }
    panel.preferences.putString(PreferenceKeys::kFilePreviewViewType, "Side view");
    EXPECT_EQ(pngSize(panel.panel->createFilePreviewPng()), QSize(1000, 700));
}

TEST_F(RocketPanelPreviewTest, AttachingAPreviewSetsTheDocumentsStorageOptions)
{
    // attachPreviewToDocument(): the PNG into the default storage options, true.
    const PreviewPanel panel(true);
    ASSERT_TRUE(panel.isReady());
    OpenRocketDocument& document = *panel.design.document;
    EXPECT_FALSE(document.getDefaultStorageOptions().getPreviewImage().has_value());
    EXPECT_TRUE(panel.panel->attachPreviewToDocument(document, FigureView::TOP, 1000, 600, 800));
    const std::optional<std::vector<std::byte>>& preview =
        document.getDefaultStorageOptions().getPreviewImage();
    ASSERT_TRUE(preview.has_value());
    EXPECT_EQ(pngSize(preview), QSize(1000, 600));
}

TEST_F(RocketPanelPreviewTest, PreviewGeneratedThroughRocketPanelIsPersisted)
{
    // Port of PreviewPersistenceTest.previewGeneratedThroughRocketPanelIsPersisted (swing). The
    // panel of a new design, never shown, attaches its side view at (640, 480, 720) (640 x 700
    // in the probe's PREVIEW line); the core's saver writes those bytes as preview.png, byte for
    // byte. The GUI's saves add it through DocumentFileOperations::previewImage(), whose archive
    // DocumentFileOperationsTests checks.
    const std::unique_ptr<OpenRocketDocument> document =
        OpenRocketDocumentFactory::createNewRocket();
    InMemoryPreferences preferences;
    RocketPanel         panel(*document, preferences, nullptr);

    EXPECT_TRUE(panel.attachPreviewToDocument(*document, FigureView::SIDE, 640, 480, 720))
        << "Preview image should be attached to the document";
    ASSERT_TRUE(document->getDefaultStorageOptions().getPreviewImage().has_value())
        << "Document storage options should now contain preview bytes";
    // A copy: the save clears the options' image (Java keeps the array it read).
    const std::vector<std::byte> storedPreview =
        document->getDefaultStorageOptions().getPreviewImage().value_or(std::vector<std::byte>());
    EXPECT_FALSE(storedPreview.empty()) << "Stored preview data should be non-empty";
    EXPECT_EQ(pngSizeOf(storedPreview), QSize(640, 700));

    const QtRocket::Test::TempDir directory;
    const std::filesystem::path   tempFile = directory.resolve("preview-auto.ork");
    GeneralRocketSaver            saver(preferences);
    const Result<void>            saved = saver.save(tempFile, *document);
    ASSERT_TRUE(saved.has_value()) << saved.error().toString();

    const Result<ZipArchive> zip = Gui::Test::savedArchiveOf(tempFile);
    ASSERT_TRUE(zip.has_value()) << zip.error().toString();
    const std::vector<std::byte>* const previewEntry = zip->find("preview.png");
    ASSERT_NE(previewEntry, nullptr) << "Saved ORK must contain preview.png generated via panel";
    EXPECT_EQ(*previewEntry, storedPreview) << "Saved preview should match the panel-generated PNG";
}

}  // namespace

}  // namespace QtRocket::Gui

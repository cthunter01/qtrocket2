// The hover preview of the texture combo box (Java: DecalPreviewPopup, swing
// gui/components/DecalPreviewPopup.java): its window, its texts and the bound of its picture.
// OpenRocket has no test of it: its labels are pinned from tools/openrocket-probes/decal-model ("==
// popup": updateContent() of the placeholder, of a used image, of an unused one and of one whose
// file has gone), with the uses' "(outside)" of QtRocket's (DecalListModel's deviations).

#include "QtRocket/gui/widgets/DecalPreviewPopup.h"

#include <filesystem>
#include <memory>

#include <QLabel>
#include <QPalette>
#include <QPixmap>
#include <QPoint>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "ImageReadback.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/FileSystemAttachmentFactory.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/widgets/DecalListModel.h"
#include "QtRocket/util/BugError.h"
#include "SimulationRunTestSupport.h"
#include "TestTempDir.h"
#include "widgets/DecalTestSupport.h"
#include "widgets/WidgetTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using DecalPreviewPopupTest = Test::GuiTest;
using Side                  = AppearanceEditing::Side;
using Test::AppearanceSection;
using Test::componentNamed;
using Test::copyDecalFixture;
using Test::ExampleDesign;

/// "A simple model rocket" with the body tube's texture section, its decal list and a widget that
/// owns the popups of a test.
struct ExampleSection
{
    ExampleDesign     example{ExampleDesign::kSimpleModelRocket};
    AppearanceSection section{componentNamed(example.document(), "Body tube")};
    DecalListModel    model{example.document(), section.selection(), Side::OUTSIDE, nullptr};
    QWidget           owner;

    /// The row of the image named @p name; 0 when there is none.
    [[nodiscard]] int rowOf(const QString& name) const
    {
        return static_cast<int>(Test::itemTexts(model).indexOf(name));
    }
};

TEST_F(DecalPreviewPopupTest, IsAHiddenToolTipWindowOfItsParent)
{
    QWidget                  owner;
    const DecalPreviewPopup& popup = *makeChild<DecalPreviewPopup>(&owner);
    EXPECT_TRUE(popup.isWindow());
    EXPECT_EQ(popup.windowType(), Qt::ToolTip);
    EXPECT_EQ(popup.parentWidget(), &owner);
    EXPECT_FALSE(popup.isVisible());
    EXPECT_EQ(popup.focusPolicy(), Qt::NoFocus);
    EXPECT_TRUE(popup.testAttribute(Qt::WA_ShowWithoutActivating));
    EXPECT_EQ(popup.backgroundRole(), QPalette::ToolTipBase);
    EXPECT_EQ(popup.foregroundRole(), QPalette::ToolTipText);
    // Java: TextureComboBox's previewPopup and DecalPreviewPopup's fields.
    EXPECT_EQ(popup.objectName(), QStringLiteral("previewPopup"));
    EXPECT_EQ(popup.titleLabel().objectName(), QStringLiteral("titleLabel"));
    EXPECT_EQ(popup.imageLabel().objectName(), QStringLiteral("imageLabel"));
    EXPECT_EQ(popup.imageWrapper().objectName(), QStringLiteral("imageWrapper"));
    EXPECT_EQ(popup.usageLabel().objectName(), QStringLiteral("usageLabel"));
    EXPECT_EQ(popup.usageArea().objectName(), QStringLiteral("usageArea"));
    // Probe: imagePreferred=150x150, the uses wrapped at word boundaries.
    EXPECT_EQ(popup.imageLabel().minimumSize(), QSize(150, 150));
    EXPECT_TRUE(popup.usageArea().wordWrap());
    EXPECT_EQ(popup.usageLabel().text(), QStringLiteral("Used by"));
    EXPECT_THROW(static_cast<void>(DecalPreviewPopup(nullptr)), BugError);
}

TEST_F(DecalPreviewPopupTest, ShowsThePlaceholdersTitleAlone)
{
    // Probe "== popup", <none>: the title, bold; no picture, no "Used by", no uses.
    ExampleSection     example;
    DecalPreviewPopup& popup = *makeChild<DecalPreviewPopup>(&example.owner);
    popup.setContent(example.model.previewData(0));
    EXPECT_EQ(popup.titleLabel().text(), QStringLiteral("No texture applied (solid color only)"));
    EXPECT_TRUE(popup.titleLabel().font().bold());
    EXPECT_TRUE(popup.imageWrapper().isHidden());
    EXPECT_TRUE(popup.usageLabel().isHidden());
    EXPECT_TRUE(popup.usageArea().isHidden());
    EXPECT_TRUE(popup.usageArea().text().isEmpty());
    EXPECT_TRUE(popup.imageLabel().pixmap().isNull());
}

TEST_F(DecalPreviewPopupTest, ShowsAUsedImagesPictureAndUses)
{
    // Probe "== popup", used: the picture 64x64, no text in its place, "- Body tube" (here with
    // "(outside)").
    ExampleSection     example;
    DecalPreviewPopup& popup = *makeChild<DecalPreviewPopup>(&example.owner);
    popup.setContent(example.model.previewData(1));
    EXPECT_EQ(popup.titleLabel().text(), QStringLiteral("decals/BodyStripe.png"));
    EXPECT_TRUE(popup.titleLabel().font().bold());
    EXPECT_FALSE(popup.imageWrapper().isHidden());
    EXPECT_EQ(popup.imageLabel().pixmap().size(), QSize(64, 64));
    EXPECT_TRUE(popup.imageLabel().text().isEmpty());
    EXPECT_FALSE(popup.usageLabel().isHidden());
    EXPECT_FALSE(popup.usageArea().isHidden());
    EXPECT_EQ(popup.usageArea().text(), QStringLiteral("- Body tube (outside)"));

    // Back to the placeholder and to the image again (Java's updateContent() shows each part
    // again).
    popup.setContent(example.model.previewData(0));
    popup.setContent(example.model.previewData(1));
    EXPECT_FALSE(popup.imageWrapper().isHidden());
    EXPECT_FALSE(popup.usageArea().isHidden());
    EXPECT_EQ(popup.imageLabel().pixmap().size(), QSize(64, 64));
}

TEST_F(DecalPreviewPopupTest, ShowsAnUnusedImageAndOneWithoutPicture)
{
    // Probe "== popup", unused (wide.png: 140x93, "Not used by any components") and missing
    // ("Preview not available").
    const QtRocket::Test::TempDir directory;
    ExampleSection                example;
    OpenRocketDocument&           document = example.example.document();
    const std::filesystem::path   wide     = copyDecalFixture("wide.png", directory.path());
    EXPECT_EQ(Gui::Test::readImageFile(wide).size, QSize(300, 200));
    static_cast<void>(document.getDecalImage(FileSystemAttachmentFactory::getFileAttachment(wide)));
    static_cast<void>(document.getDecalImage(
        FileSystemAttachmentFactory::getFileAttachment(directory.resolve("gone/missing.png"))));
    example.model.refresh();
    DecalPreviewPopup& popup = *makeChild<DecalPreviewPopup>(&example.owner);

    popup.setContent(example.model.previewData(example.rowOf(QStringLiteral("decals/wide.png"))));
    EXPECT_EQ(popup.titleLabel().text(), QStringLiteral("decals/wide.png"));
    EXPECT_EQ(popup.imageLabel().pixmap().size(), QSize(140, 93));
    EXPECT_EQ(popup.usageArea().text(), QStringLiteral("Not used by any components"));

    popup.setContent(
        example.model.previewData(example.rowOf(QStringLiteral("decals/missing.png"))));
    EXPECT_EQ(popup.titleLabel().text(), QStringLiteral("decals/missing.png"));
    EXPECT_TRUE(popup.imageLabel().pixmap().isNull());
    EXPECT_EQ(popup.imageLabel().text(), QStringLiteral("Preview not available"));
    EXPECT_FALSE(popup.imageWrapper().isHidden());
    EXPECT_EQ(popup.usageArea().text(), QStringLiteral("Not used by any components"));
}

TEST_F(DecalPreviewPopupTest, UsageTextPutsEachUseOnALineOfItsOwn)
{
    // Java: formatUsageLines(), "- " before each.
    EXPECT_EQ(DecalPreviewPopup::usageText({}), QString());
    EXPECT_EQ(DecalPreviewPopup::usageText(
                  {QStringLiteral("Body tube (outside)"), QStringLiteral("Body tube (inside)")}),
              QStringLiteral("- Body tube (outside)\n- Body tube (inside)"));
}

TEST_F(DecalPreviewPopupTest, ShowAtShowsItThereAndHidePopupHidesIt)
{
    ExampleSection                          example;
    DecalPreviewPopup&                      popup = *makeChild<DecalPreviewPopup>(&example.owner);
    const Gui::Test::OffscreenPopupWarnings warnings;
    popup.showAt(QPoint(120, 80), example.model.previewData(1));
    EXPECT_TRUE(popup.isVisible());
    EXPECT_EQ(popup.pos(), QPoint(120, 80));
    EXPECT_EQ(popup.size(), popup.sizeHint());
    EXPECT_GE(popup.width(), DecalPreviewPopup::kImageSize);

    // Shown again elsewhere while it shows: moved, with the other item's texts.
    popup.showAt(QPoint(200, 90), example.model.previewData(2));
    EXPECT_TRUE(popup.isVisible());
    EXPECT_EQ(popup.pos(), QPoint(200, 90));
    EXPECT_EQ(popup.titleLabel().text(), QStringLiteral("decals/TailStripe.png"));

    popup.hidePopup();
    EXPECT_FALSE(popup.isVisible());
    popup.hidePopup();
    EXPECT_FALSE(popup.isVisible());
}

}  // namespace

}  // namespace QtRocket::Gui

#include "QtRocket/print/PaperOrientation.h"

#include <optional>

#include <gtest/gtest.h>

#include "QtRocket/print/PageSize.h"
#include "QtRocket/print/PaperSize.h"

namespace
{

using QtRocket::displayName;
using QtRocket::kAllPaperOrientations;
using QtRocket::orient;
using QtRocket::PageSize;
using QtRocket::PaperOrientation;
using QtRocket::paperOrientationFromName;
using QtRocket::paperOrientationName;
using QtRocket::paperPageSize;
using QtRocket::PaperSize;

// The answers are Java's: OpenRocket's PaperOrientation over iText's Rectangle (JDK 17, printed
// by the probe print-foundation, tools/openrocket-print/probes).

TEST(PaperOrientation, NamesAreJavas)
{
    ASSERT_EQ(kAllPaperOrientations.size(), 2U);
    EXPECT_EQ(kAllPaperOrientations[0], PaperOrientation::PORTRAIT);
    EXPECT_EQ(kAllPaperOrientations[1], PaperOrientation::LANDSCAPE);
    EXPECT_EQ(paperOrientationName(PaperOrientation::PORTRAIT), "PORTRAIT");
    EXPECT_EQ(paperOrientationName(PaperOrientation::LANDSCAPE), "LANDSCAPE");
    EXPECT_EQ(displayName(PaperOrientation::PORTRAIT), "Portrait");
    EXPECT_EQ(displayName(PaperOrientation::LANDSCAPE), "Landscape");
    EXPECT_EQ(paperOrientationFromName("LANDSCAPE"), PaperOrientation::LANDSCAPE);
    EXPECT_EQ(paperOrientationFromName("PORTRAIT"), PaperOrientation::PORTRAIT);
    EXPECT_EQ(paperOrientationFromName("Landscape"), std::nullopt);
}

TEST(PaperOrientation, PortraitKeepsThePage)
{
    EXPECT_EQ(orient(PaperOrientation::PORTRAIT, paperPageSize(PaperSize::LETTER)),
              (PageSize{.width = 612.0F, .height = 792.0F, .rotation = 0}));
}

TEST(PaperOrientation, LandscapeTurnsThePageAsIText)
{
    // Rectangle.rotate(): the sides swapped, getRotation() 90; iText writes a MediaBox of
    // 612 x 792 with /Rotate 90 and lays out on 792 x 612.
    EXPECT_EQ(orient(PaperOrientation::LANDSCAPE, paperPageSize(PaperSize::LETTER)),
              (PageSize{.width = 792.0F, .height = 612.0F, .rotation = 90}));
    EXPECT_EQ(orient(PaperOrientation::LANDSCAPE, paperPageSize(PaperSize::A1)),
              (PageSize{.width = 2384.0F, .height = 1684.0F, .rotation = 90}));
    // Turned twice: a half turn (iText keeps the rotation modulo 360).
    const PageSize turned = orient(PaperOrientation::LANDSCAPE, paperPageSize(PaperSize::A4));
    EXPECT_EQ(orient(PaperOrientation::LANDSCAPE, turned),
              (PageSize{.width = 595.0F, .height = 842.0F, .rotation = 180}));
    EXPECT_EQ(orient(PaperOrientation::LANDSCAPE,
                     PageSize{.width = 1.0F, .height = 2.0F, .rotation = 270}),
              (PageSize{.width = 2.0F, .height = 1.0F, .rotation = 0}));
}

}  // namespace

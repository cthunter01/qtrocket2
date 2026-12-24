#include "QtRocket/print/PrintableNoseCone.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <limits>
#include <memory>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure/PathSegment.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/PrintUnit.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/TransitionShape.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Geometry2D.h"
#include "file/DesignFileEnvironment.h"
#include "goldens/GoldenExamples.h"
#include "print/PrintItemTranscript.h"
#include "print/PrintTemplateDesigns.h"

// The nose cone templates against OpenRocket's (commit 5f164fd0e): "A simple model rocket" as the
// print-templates scout's probe recorded it (PrintTemplatesProbe of the Milestone 8 scouting; the
// golden family print-templates of tools/openrocket-print holds the same records), and the cones
// of the synthetic design "edge-nosecones" at a print offset through the probe part-templates
// (tools/openrocket-print/probes, the same notation), which shows OpenRocket bugs 195 and 196.
// Coordinates within kTranscriptTolerance (4 decimals).

namespace
{

using QtRocket::LoadedDocument;
using QtRocket::NoseCone;
using QtRocket::PathSegment;
using QtRocket::Point2D;
using QtRocket::PrintableNoseCone;
using QtRocket::PrintItem;
using QtRocket::PrintUnit;
using QtRocket::Result;
using QtRocket::TransitionShape;
using QtRocket::Test::DesignFileEnvironment;
using QtRocket::Test::ExampleSource;
using QtRocket::Test::findGoldenExample;
using QtRocket::Test::GoldenExample;
using QtRocket::Test::itemsMatchTranscript;
using QtRocket::Test::itemsNear;
using QtRocket::Test::loadSettledGoldenExample;
using QtRocket::Test::noseConesToPrint;

constexpr auto kSimpleModelRocketNoseCone = std::to_array<std::string_view>({
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M 0.5669,283.4643 L 0.5712,280.315 L 0.5842,277.1654 L 0.6057,274.0157 L 0.6358,270.8661 L 0.6746,267.7165 L 0.722,264.5669 L 0.778,261.4173 L 0.8426,258.2677 L 0.9159,255.1181 L 0.9977,251.9685 L 1.0882,248.8189 L 1.1873,245.6693 L 1.2951,242.5197 L 1.4114,239.3701 L 1.5364,236.2205 L 1.6701,233.0709 L 1.8124,229.9213 L 1.9633,226.7717 L 2.1229,223.622 L 2.2911,220.4724 L 2.468,217.3228 L 2.6535,214.1732 L 2.8477,211.0236 L 3.0505,207.874 L 3.2621,204.7244 L 3.4823,201.5748 L 3.7111,198.4252 L 3.9487,195.2756 L 4.195,192.126 L 4.4499,188.9764 L 4.7136,185.8268 L 4.9859,182.6772 L 5.267,179.5276 L 5.5568,176.378 L 5.8553,173.2283 L 6.1626,170.0787 L 6.4786,166.9291 L 6.8033,163.7795 L 7.1369,160.6299 L 7.4791,157.4803 L 7.8302,154.3307 L 8.19,151.1811 L 8.5586,148.0315 L 8.936,144.8819 L 9.3222,141.7323 L 9.7172,138.5827 L 10.1211,135.4331 L 10.5337,132.2835 L 10.9553,129.1339 L 11.3856,125.9843 L 11.8249,122.8346 L 12.273,119.685 L 12.73,116.5354 L 13.1958,113.3858 L 13.6706,110.2362 L 14.1543,107.0866 L 14.6469,103.937 L 15.1485,100.7874 L 15.659,97.6378 L 16.1785,94.4882 L 16.707,91.3386 L 17.2444,88.189 L 17.7908,85.0394 L 18.3463,81.8898 L 18.9108,78.7402 L 19.4843,75.5906 L 20.0668,72.4409 L 20.6585,69.2913 L 21.2592,66.1417 L 21.869,62.9921 L 22.4879,59.8425 L 23.116,56.6929 L 23.7532,53.5433 L 24.3995,50.3937 L 25.055,47.2441 L 25.7197,44.0945 L 26.3937,40.9449 L 27.0768,37.7953 L 27.7692,34.6457 L 28.4708,31.4961 L 29.1817,28.3465 L 29.9019,25.1969 L 30.6314,22.0472 L 31.3702,18.8976 L 32.1183,15.748 L 32.8759,12.5984 L 33.6428,9.4488 L 34.4191,6.2992 L 35.2048,3.1496 L 35.9999,0.0003 L 36.0001,0.0003 L 36.7952,3.1496 L 37.5809,6.2992 L 38.3572,9.4488 L 39.1241,12.5984 L 39.8817,15.748 L 40.6298,18.8976 L 41.3686,22.0472 L 42.0981,25.1969 L 42.8183,28.3465 L 43.5292,31.4961 L 44.2308,34.6457 L 44.9232,37.7953 L 45.6063,40.9449 L 46.2803,44.0945 L 46.945,47.2441 L 47.6005,50.3937 L 48.2468,53.5433 L 48.884,56.6929 L 49.5121,59.8425 L 50.131,62.9921 L 50.7408,66.1417 L 51.3415,69.2913 L 51.9332,72.4409 L 52.5157,75.5906 L 53.0892,78.7402 L 53.6537,81.8898 L 54.2092,85.0394 L 54.7556,88.189 L 55.293,91.3386 L 55.8215,94.4882 L 56.341,97.6378 L 56.8515,100.7874 L 57.3531,103.937 L 57.8457,107.0866 L 58.3294,110.2362 L 58.8042,113.3858 L 59.27,116.5354 L 59.727,119.685 L 60.1751,122.8346 L 60.6144,125.9843 L 61.0447,129.1339 L 61.4663,132.2835 L 61.8789,135.4331 L 62.2828,138.5827 L 62.6778,141.7323 L 63.064,144.8819 L 63.4414,148.0315 L 63.81,151.1811 L 64.1698,154.3307 L 64.5209,157.4803 L 64.8631,160.6299 L 65.1967,163.7795 L 65.5214,166.9291 L 65.8374,170.0787 L 66.1447,173.2283 L 66.4432,176.378 L 66.733,179.5276 L 67.0141,182.6772 L 67.2864,185.8268 L 67.5501,188.9764 L 67.805,192.126 L 68.0513,195.2756 L 68.2889,198.4252 L 68.5177,201.5748 L 68.7379,204.7244 L 68.9495,207.874 L 69.1523,211.0236 L 69.3465,214.1732 L 69.532,217.3228 L 69.7089,220.4724 L 69.8771,223.622 L 70.0367,226.7717 L 70.1876,229.9213 L 70.3299,233.0709 L 70.4636,236.2205 L 70.5886,239.3701 L 70.7049,242.5197 L 70.8127,245.6693 L 70.9118,248.8189 L 71.0023,251.9685 L 71.0841,255.1181 L 71.1574,258.2677 L 71.222,261.4173 L 71.278,264.5669 L 71.3254,267.7165 L 71.3642,270.8661 L 71.3943,274.0157 L 71.4158,277.1654 L 71.4288,280.315 L 71.4331,283.4643 L 0.5669,283.4643 Z)",
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M 68.5984,283.4646 L 68.5984,340.1575 L 3.4016,340.1575 L 3.4016,283.4646 L 68.5984,283.4646 Z)",
});

constexpr auto kWideShoulderAt21 = std::to_array<std::string_view>({
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M 106,21 L 49.3071,162.7323 L 162.6929,162.7323 L 106,21 Z)",
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M 191.0394,162.7323 L 191.0394,219.4252 L 20.9606,219.4252 L 20.9606,162.7323 L 191.0394,162.7323 Z)",
});

constexpr auto kTailConeAt21And435 = std::to_array<std::string_view>({
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M 77.8965,605.0785 L 69.5722,603.189 L 66.1147,601.2992 L 63.4844,599.4094 L 61.2863,597.5197 L 59.3667,595.6299 L 57.6466,593.7402 L 56.0791,591.8504 L 54.6334,589.9606 L 53.2881,588.0709 L 52.0277,586.1811 L 50.8402,584.2913 L 49.7166,582.4016 L 48.6495,580.5118 L 47.6328,578.622 L 46.6618,576.7323 L 45.7323,574.8425 L 44.8408,572.9528 L 43.9843,571.063 L 43.1602,569.1732 L 42.3663,567.2835 L 41.6006,565.3937 L 40.8613,563.5039 L 40.147,561.6142 L 39.4562,559.7244 L 38.7877,557.8346 L 38.1404,555.9449 L 37.5132,554.0551 L 36.9052,552.1654 L 36.3156,550.2756 L 35.7436,548.3858 L 35.1885,546.4961 L 34.6497,544.6063 L 34.1265,542.7165 L 33.6185,540.8268 L 33.125,538.937 L 32.6457,537.0472 L 32.18,535.1575 L 31.7276,533.2677 L 31.288,531.378 L 30.861,529.4882 L 30.4462,527.5984 L 30.0432,525.7087 L 29.6517,523.8189 L 29.2716,521.9291 L 28.9025,520.0394 L 28.5442,518.1496 L 28.1964,516.2598 L 27.8589,514.3701 L 27.5316,512.4803 L 27.2141,510.5906 L 26.9064,508.7008 L 26.6083,506.811 L 26.3196,504.9213 L 26.0401,503.0315 L 25.7697,501.1417 L 25.5082,499.252 L 25.2556,497.3622 L 25.0117,495.4724 L 24.7763,493.5827 L 24.5494,491.6929 L 24.3309,489.8031 L 24.1206,487.9134 L 23.9184,486.0236 L 23.7243,484.1339 L 23.5382,482.2441 L 23.36,480.3543 L 23.1896,478.4646 L 23.027,476.5748 L 22.872,474.685 L 22.7246,472.7953 L 22.5848,470.9055 L 22.4525,469.0157 L 22.3276,467.126 L 22.2102,465.2362 L 22.1,463.3465 L 21.9972,461.4567 L 21.9016,459.5669 L 21.8133,457.6772 L 21.7321,455.7874 L 21.6581,453.8976 L 21.5913,452.0079 L 21.5315,450.1181 L 21.4788,448.2283 L 21.4332,446.3386 L 21.3946,444.4488 L 21.3631,442.5591 L 21.3386,440.6693 L 21.3211,438.7795 L 21.3106,436.8898 L 21.3071,435.0003 L 134.6929,435.0003 L 134.6894,436.8898 L 134.6789,438.7795 L 134.6614,440.6693 L 134.6369,442.5591 L 134.6054,444.4488 L 134.5668,446.3386 L 134.5212,448.2283 L 134.4685,450.1181 L 134.4087,452.0079 L 134.3419,453.8976 L 134.2679,455.7874 L 134.1867,457.6772 L 134.0984,459.5669 L 134.0028,461.4567 L 133.9,463.3465 L 133.7898,465.2362 L 133.6724,467.126 L 133.5475,469.0157 L 133.4152,470.9055 L 133.2754,472.7953 L 133.128,474.685 L 132.973,476.5748 L 132.8104,478.4646 L 132.64,480.3543 L 132.4618,482.2441 L 132.2757,484.1339 L 132.0816,486.0236 L 131.8794,487.9134 L 131.6691,489.8031 L 131.4506,491.6929 L 131.2237,493.5827 L 130.9883,495.4724 L 130.7444,497.3622 L 130.4918,499.252 L 130.2303,501.1417 L 129.9599,503.0315 L 129.6804,504.9213 L 129.3917,506.811 L 129.0936,508.7008 L 128.7859,510.5906 L 128.4684,512.4803 L 128.1411,514.3701 L 127.8036,516.2598 L 127.4558,518.1496 L 127.0975,520.0394 L 126.7284,521.9291 L 126.3483,523.8189 L 125.9568,525.7087 L 125.5538,527.5984 L 125.139,529.4882 L 124.712,531.378 L 124.2724,533.2677 L 123.82,535.1575 L 123.3543,537.0472 L 122.875,538.937 L 122.3815,540.8268 L 121.8735,542.7165 L 121.3503,544.6063 L 120.8115,546.4961 L 120.2564,548.3858 L 119.6844,550.2756 L 119.0948,552.1654 L 118.4868,554.0551 L 117.8596,555.9449 L 117.2123,557.8346 L 116.5438,559.7244 L 115.853,561.6142 L 115.1387,563.5039 L 114.3994,565.3937 L 113.6337,567.2835 L 112.8398,569.1732 L 112.0157,571.063 L 111.1592,572.9528 L 110.2677,574.8425 L 109.3382,576.7323 L 108.3672,578.622 L 107.3505,580.5118 L 106.2834,582.4016 L 105.1598,584.2913 L 103.9723,586.1811 L 102.7119,588.0709 L 101.3666,589.9606 L 99.9209,591.8504 L 98.3534,593.7402 L 96.6333,595.6299 L 94.7137,597.5197 L 92.5156,599.4094 L 89.8853,601.2992 L 86.4278,603.189 L 78.1035,605.0785 L 77.8965,605.0785 Z)",
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M 129.0236,364.1339 L 129.0236,435 L 26.9764,435 L 26.9764,364.1339 L 129.0236,364.1339 Z)",
});

/// The probe's "wide shoulder": a conical cone 0.05 long of radius 0.02 with an aft shoulder 0.02
/// long of radius 0.03, not clamped to the cone's.
[[nodiscard]] std::unique_ptr<NoseCone> wideShoulderCone()
{
    auto cone = std::make_unique<NoseCone>(TransitionShape::CONICAL, 0.05, 0.02);
    cone->setAftShoulderLength(0.02);
    cone->setAftShoulderRadius(0.03, false);
    return cone;
}

/// The probe's "tail cone": an ellipsoid cone 0.06 long of radius 0.02, flipped, with a shoulder
/// (its fore shoulder once flipped) 0.025 long of radius 0.018.
[[nodiscard]] std::unique_ptr<NoseCone> tailCone()
{
    auto cone = std::make_unique<NoseCone>(TransitionShape::ELLIPSOID, 0.06, 0.02);
    cone->setFlipped(true);
    cone->setShoulderLength(0.025);
    cone->setShoulderRadius(0.018);
    return cone;
}

/// The smallest and the largest x (@p y: y) of every point of @p items' paths.
[[nodiscard]] std::pair<double, double> extentOf(std::span<const PrintItem> items, bool y)
{
    double low  = std::numeric_limits<double>::infinity();
    double high = -std::numeric_limits<double>::infinity();
    for (const PrintItem& item : items)
    {
        for (const PathSegment& segment : item.path().segments())
        {
            for (int i = 0; i < segment.pointCount(); ++i)
            {
                const Point2D p = segment.points.at(static_cast<std::size_t>(i));
                low             = std::min(low, y ? p.y : p.x);
                high            = std::max(high, y ? p.y : p.x);
            }
        }
    }
    return {low, high};
}

/// @p items, each moved by (@p dx, @p dy).
[[nodiscard]] std::vector<PrintItem> movedItems(std::span<const PrintItem> items, double dx,
                                                double dy)
{
    std::vector<PrintItem> moved;
    for (const PrintItem& item : items)
    {
        moved.push_back(item.translated(dx, dy));
    }
    return moved;
}

/// The nose cone template of the example "A simple model rocket" (null, and a failure, when it
/// does not load or has another number of nose cones).
[[nodiscard]] std::unique_ptr<PrintableNoseCone> simpleModelRocketsNoseCone()
{
    const GoldenExample* const example = findGoldenExample("A simple model rocket.ork");
    if (example == nullptr)
    {
        ADD_FAILURE() << "no example A simple model rocket.ork";
        return nullptr;
    }
    const Result<LoadedDocument> loaded = loadSettledGoldenExample(
        *example, ExampleSource::ORIGINAL, DesignFileEnvironment::Presets::NONE);
    if (!loaded)
    {
        ADD_FAILURE() << loaded.error().message;
        return nullptr;
    }
    const std::vector<const NoseCone*> cones = noseConesToPrint(loaded->document->getRocket());
    if (cones.size() != 1)
    {
        ADD_FAILURE() << cones.size() << " nose cones";
        return nullptr;
    }
    return std::make_unique<PrintableNoseCone>(*cones.front());
}

TEST(PrintableNoseCone, ASimpleModelRocketsIsOpenRockets)
{
    // The ogive's side profile turned tip up, h / 2 = 36 right of the axis, and its shoulder.
    const std::unique_ptr<PrintableNoseCone> part = simpleModelRocketsNoseCone();
    ASSERT_NE(part, nullptr);
    EXPECT_EQ(part->getWidth(), 74);
    EXPECT_EQ(part->getHeight(), 344);
    EXPECT_EQ(part->getXOffset(), 0);
    EXPECT_EQ(part->getYOffset(), 0.0);
    EXPECT_TRUE(itemsMatchTranscript(part->paintComponent(), kSimpleModelRocketNoseCone));
    EXPECT_EQ(part->print(), part->paintComponent());
}

TEST(PrintableNoseCone, AtAnOffsetTheDrawingMovesByIt)
{
    // The turn and the translation are one matrix, which may round otherwise than moving the
    // drawing at the origin.
    NoseCone cone(TransitionShape::OGIVE, 0.10, 0.02);
    cone.setAftShoulderLength(0.03);
    cone.setAftShoulderRadius(0.019);
    PrintableNoseCone            part(cone);
    const std::vector<PrintItem> atOrigin = part.paintComponent();
    part.setPrintOffset(256, 439);
    EXPECT_TRUE(itemsNear(part.print(), movedItems(atOrigin, 256, 439), 1e-9));
    EXPECT_EQ(part.getWidth(), 117);
    EXPECT_EQ(part.getHeight(), 372);
}

TEST(PrintableNoseCone, AWideShoulderIsDrawnInItsOwnSlot)
{
    // OpenRocket bug 195: the slot is as wide as the shoulder, 174 points, and the drawing moves
    // right by the shoulder's overhang, (int) toPoints(0.03 - 0.02) = 28 points. Java moves it to
    // x = 28 + 21 = 49 from the page's edge, where the page-fit layout's first column is, whatever
    // the part's offset (the probe part-templates at the offset (218, 21), and the family's
    // OpenRocket record at (0, 0) and (100, 50): the same x).
    const std::unique_ptr<NoseCone> cone = wideShoulderCone();
    PrintableNoseCone               part(*cone);
    EXPECT_EQ(part.getWidth(), 174);
    EXPECT_EQ(part.getHeight(), 202);
    EXPECT_EQ(part.getXOffset(), 28);
    part.setPrintOffset(21, 21);
    const std::vector<PrintItem> firstColumn = part.print();
    EXPECT_TRUE(itemsMatchTranscript(firstColumn, kWideShoulderAt21));
    // In another column it is drawn in its own slot, 218 to 392, not over its neighbour's.
    part.setPrintOffset(218, 21);
    const std::vector<PrintItem> secondColumn = part.print();
    EXPECT_FALSE(itemsMatchTranscript(secondColumn, kWideShoulderAt21));
    EXPECT_TRUE(itemsNear(secondColumn, movedItems(firstColumn, 197, 0), 1e-9));
    const auto [left, right] = extentOf(secondColumn, false);
    EXPECT_GT(left, 218 - 0.05);
    EXPECT_LT(right, 218 + 174);
}

TEST(PrintableNoseCone, ATailConesShoulderIsDrawnInItsSlot)
{
    // OpenRocket bug 196: a flipped cone's shoulder is at its fore end, above the tip of the
    // turned profile. Java's slot is 117 x 174, without the shoulder, which it draws above the
    // slot (the probe part-templates at the offset (21, 435): from y = 364.1339). Here the slot is
    // 0.025 m (70.87
    // points) taller and the drawing moves down by as much.
    const std::unique_ptr<NoseCone> cone = tailCone();
    PrintableNoseCone               part(*cone);
    EXPECT_EQ(part.getWidth(), 117);
    EXPECT_EQ(part.getHeight(), 244);
    EXPECT_EQ(part.getXOffset(), 0);
    EXPECT_EQ(part.getYOffset(), 0.025 * toPoints(PrintUnit::METERS, 1));
    part.setPrintOffset(21, 435);
    const std::vector<PrintItem> items = part.print();
    EXPECT_FALSE(itemsMatchTranscript(items, kTailConeAt21And435));
    EXPECT_TRUE(
        itemsMatchTranscript(movedItems(items, 0, -part.getYOffset()), kTailConeAt21And435));
    const auto [top, bottom] = extentOf(items, true);
    EXPECT_NEAR(top, 435, 1e-9);
    EXPECT_LT(bottom, 435 + 244);
}

}  // namespace

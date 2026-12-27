#include "QtRocket/file/rocksim/export/CustomFinSetDto.h"

// The freeform fin set of the RockSim export, rule by rule (OpenRocket's CustomFinSetDTO.java:
// 31-47): a fin set with its outline. OpenRocket's JUnit tests pin none of this: the expectations
// are the Java source's.

#include <array>
#include <cstddef>
#include <limits>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/file/rocksim/export/RockSimExportContext.h"
#include "QtRocket/file/rocksim/export/RockSimXmlWriter.h"
#include "QtRocket/rocket/FreeformFinSet.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Strings.h"
#include "file/rocksim/export/RockSimExportTestSupport.h"

namespace
{

using QtRocket::Coordinate;
using QtRocket::CustomFinSetDto;
using QtRocket::FreeformFinSet;
using QtRocket::RockSimExportContext;
using QtRocket::Test::rktElementText;
using QtRocket::Test::rktFieldNames;
using QtRocket::Test::rktTextOf;

/// The text of the custom fin set element of @p fins, made with a context of its own.
[[nodiscard]] std::string customFinSetTextOf(const FreeformFinSet& fins)
{
    RockSimExportContext context;
    return rktTextOf(CustomFinSetDto(fins, context));
}

// JAXB's order: the base part's fields, the fin set's thirteen and then PointList, in the
// element <CustomFinSet>.
TEST(CustomFinSetDto, ACustomFinSetWritesItsPointListAfterTheFinSets)
{
    const FreeformFinSet fins;
    const std::string    text = customFinSetTextOf(fins);
    EXPECT_TRUE(text.starts_with("<CustomFinSet>\n"));
    EXPECT_TRUE(text.ends_with("\n</CustomFinSet>"));
    const std::vector<std::string> fields = rktFieldNames(text);
    // No appearance: 20 fields of the base part.
    ASSERT_EQ(fields.size(), 34U);
    EXPECT_EQ(fields[20], "FinCount");
    EXPECT_EQ(fields[32], "CantAngle");
    EXPECT_EQ(fields[33], "PointList");
}

// The fin set's fields are FinSetDto's, with the shape code of a freeform fin set and none of a
// trapezoid's lengths.
TEST(CustomFinSetDto, TheFinSetsFieldsAreAFreeformFinSets)
{
    FreeformFinSet fins;
    fins.setFinCount(5);
    fins.setThickness(0.002);
    const std::string text = customFinSetTextOf(fins);
    EXPECT_EQ(rktElementText(text, "FinCount"), "5");
    EXPECT_EQ(rktElementText(text, "Thickness"), "2.0");
    EXPECT_EQ(rktElementText(text, "ShapeCode"), "2");
    EXPECT_EQ(rktElementText(text, "RootChord"), "0.0");
    EXPECT_EQ(rktElementText(text, "SemiSpan"), "0.0");
    EXPECT_EQ(rktElementText(text, "Len"), "0.0");
}

// PointList (CustomFinSetDTO.java:37-47): the fin's points from the last to the first, each as
// its x and y in mm with a comma between them and a bar after them.
TEST(CustomFinSetDto, ThePointListHoldsThePointsInReverseOrder)
{
    FreeformFinSet fins;
    fins.setPoints(
        std::array<Coordinate, 4>{Coordinate{0.0, 0.0, 0.0}, Coordinate{0.125, 0.25, 0.0},
                                  Coordinate{0.375, 0.25, 0.0}, Coordinate{0.5, 0.0, 0.0}});
    EXPECT_EQ(rktElementText(customFinSetTextOf(fins), "PointList"),
              "500.0,0.0|375.0,250.0|125.0,250.0|0.0,0.0|");
}

/// Java's convertFreeFormPoints() of @p fins, written out again: the points backwards, each
/// number as Double.toString() writes it.
[[nodiscard]] std::string pointListOf(const FreeformFinSet& fins)
{
    const std::vector<Coordinate> points = fins.getFinPoints();
    std::string                   list;
    for (std::size_t i = points.size(); i > 0; --i)
    {
        list += QtRocket::Strings::javaDoubleToString(points[i - 1].x * 1000) + "," +
                QtRocket::Strings::javaDoubleToString(points[i - 1].y * 1000) + "|";
    }
    return list;
}

// The numbers are written as Java's StringBuilder.append(double) writes them: the shortest text
// that reads back as the number, with an exponent for a small one.
TEST(CustomFinSetDto, TheNumbersAreWrittenAsJavaWritesDoubles)
{
    // A new freeform fin set: (0, 0), (0.025, 0.05), (0.075, 0.05), (0.05, 0).
    const FreeformFinSet fresh;
    EXPECT_EQ(rktElementText(customFinSetTextOf(fresh), "PointList"), pointListOf(fresh));
    EXPECT_EQ(rktElementText(customFinSetTextOf(fresh), "PointList"),
              "50.0,0.0|75.0,50.0|25.0,50.0|0.0,0.0|");

    FreeformFinSet fins;
    fins.setPoints(
        std::array<Coordinate, 4>{Coordinate{0.0, 0.0, 0.0}, Coordinate{0.0123456789, 0.0333, 0.0},
                                  Coordinate{0.05, 0.000000125, 0.0}, Coordinate{0.06, 0.0, 0.0}});
    const std::string list = rktElementText(customFinSetTextOf(fins), "PointList").value_or("?");
    EXPECT_EQ(list, pointListOf(fins));
    EXPECT_TRUE(list.starts_with("60.0,0.0|50.0,1.25E-4|")) << list;
    EXPECT_TRUE(list.ends_with("|0.0,0.0|")) << list;
}

/// Whether the element of @p fins tells its writer of a number that is NaN or an infinity.
[[nodiscard]] bool tellsNonFinite(const FreeformFinSet& fins)
{
    RockSimExportContext       context;
    QtRocket::RockSimXmlWriter writer;
    CustomFinSetDto(fins, context).write(writer);
    return writer.wroteNonFinite();
}

// A point that is NaN is written as Java writes it into its own list, and the writer knows of
// it, for the export's warning. (An infinite one is cut to the largest fin, 2.5 m; and a fin of
// more points refuses a NaN as an outline that crosses itself, so this one is a triangle.)
TEST(CustomFinSetDto, APointThatIsNoNumberIsTold)
{
    constexpr double kNaN      = std::numeric_limits<double>::quiet_NaN();
    constexpr double kInfinity = std::numeric_limits<double>::infinity();
    FreeformFinSet   fins;
    fins.setPoints(std::array<Coordinate, 3>{
        Coordinate{0.0, 0.0, 0.0}, Coordinate{0.02, kInfinity, 0.0}, Coordinate{0.06, 0.0, 0.0}});
    EXPECT_EQ(rktElementText(customFinSetTextOf(fins), "PointList"),
              "60.0,0.0|20.0,2500.0|0.0,0.0|");
    EXPECT_FALSE(tellsNonFinite(fins));

    fins.setPoints(std::array<Coordinate, 3>{Coordinate{0.0, 0.0, 0.0}, Coordinate{0.02, kNaN, 0.0},
                                             Coordinate{0.06, 0.0, 0.0}});
    EXPECT_EQ(rktElementText(customFinSetTextOf(fins), "PointList"), "60.0,0.0|20.0,NaN|0.0,0.0|");
    EXPECT_TRUE(tellsNonFinite(fins));
}

}  // namespace

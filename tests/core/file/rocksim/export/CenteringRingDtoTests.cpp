#include "QtRocket/file/rocksim/export/CenteringRingDto.h"

// The ring of the RockSim export, rule by rule (OpenRocket's CenteringRingDTO.java:14-118): the
// element of a centering ring and the base of a bulkhead's, an engine block's and a tube
// coupler's. OpenRocket's JUnit tests pin none of this: the expectations are the Java source's.

#include <memory>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/file/rocksim/export/BodyTubeDto.h"
#include "QtRocket/file/rocksim/export/RockSimExportContext.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/CenteringRing.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/rocket/position/AxialMethod.h"
#include "file/rocksim/export/RockSimAttachedPartsTestSupport.h"
#include "file/rocksim/export/RockSimExportTestSupport.h"

namespace
{

using QtRocket::BodyTube;
using QtRocket::BodyTubeDto;
using QtRocket::CenteringRing;
using QtRocket::CenteringRingDto;
using QtRocket::RockSimExportContext;
using QtRocket::Test::rktElementNumber;
using QtRocket::Test::rktElementText;
using QtRocket::Test::rktFieldNames;
using QtRocket::Test::rktPartNamed;
using QtRocket::Test::rktTextOf;

/// A centering ring named "Ring" with radii of its own: 24 mm outside and 9.5 mm inside.
[[nodiscard]] std::unique_ptr<CenteringRing> ringOfItsOwnRadii()
{
    auto ring = std::make_unique<CenteringRing>();
    ring->setName("Ring");
    ring->setOuterRadiusAutomatic(false);
    ring->setOuterRadius(0.024);
    ring->setInnerRadiusAutomatic(false);
    ring->setInnerRadius(0.0095);
    return ring;
}

/// The text of the ring element of @p ring, made with a context of its own.
[[nodiscard]] std::string ringTextOf(const CenteringRing& ring)
{
    RockSimExportContext context;
    return rktTextOf(CenteringRingDto(ring, context));
}

// JAXB's order: the base part's fields, then OD, ID, UsageCode and AutoSize, in the element
// <Ring>.
TEST(CenteringRingDto, ARingWritesItsFieldsAfterTheBaseParts)
{
    const std::string text = ringTextOf(*ringOfItsOwnRadii());
    EXPECT_TRUE(text.starts_with("<Ring>\n"));
    EXPECT_TRUE(text.ends_with("\n</Ring>"));
    const std::vector<std::string> fields = rktFieldNames(text);
    // No appearance: 20 fields of the base part.
    ASSERT_EQ(fields.size(), 24U);
    EXPECT_EQ(std::vector<std::string>(fields.begin() + 20, fields.end()),
              (std::vector<std::string>{"OD", "ID", "UsageCode", "AutoSize"}));
}

// OD and ID are the outer and inner diameters, in mm (CenteringRingDTO.java:69-72).
TEST(CenteringRingDto, TheDiametersAreInMillimetres)
{
    const std::string text = ringTextOf(*ringOfItsOwnRadii());
    EXPECT_EQ(rktElementNumber(text, "OD"), 0.024 * 2000);
    EXPECT_EQ(rktElementNumber(text, "ID"), 0.0095 * 2000);
}

// A centering ring's usage code is 0, and AutoSize is always 0: the file holds the diameters.
TEST(CenteringRingDto, ACenteringRingHasTheUsageCode0AndNoAutoSize)
{
    const std::string text = ringTextOf(*ringOfItsOwnRadii());
    EXPECT_EQ(rktElementText(text, "UsageCode"), "0");
    EXPECT_EQ(rktElementText(text, "AutoSize"), "0");

    CenteringRing automatic;
    EXPECT_TRUE(automatic.isOuterRadiusAutomatic());
    EXPECT_EQ(rktElementText(ringTextOf(automatic), "AutoSize"), "0");
}

// RockSim's usage codes, by their ordinals (CenteringRingDTO.java:19-25).
TEST(CenteringRingDto, TheUsageCodesAreRockSims)
{
    EXPECT_EQ(static_cast<int>(CenteringRingDto::UsageCode::CENTERING_RING), 0);
    EXPECT_EQ(static_cast<int>(CenteringRingDto::UsageCode::BULKHEAD), 1);
    EXPECT_EQ(static_cast<int>(CenteringRingDto::UsageCode::ENGINE_BLOCK), 2);
    EXPECT_EQ(static_cast<int>(CenteringRingDto::UsageCode::SLEEVE), 3);
    EXPECT_EQ(static_cast<int>(CenteringRingDto::UsageCode::TUBE_COUPLER), 4);
}

// The base part's fields of a ring: its radial place (a ring component's, BasePartDTO.java:158-
// 162), its material and its place along the parent (a structural component's).
TEST(CenteringRingDto, TheBasePartHoldsTheRingsPlaceAndMaterial)
{
    const std::unique_ptr<CenteringRing> ring = ringOfItsOwnRadii();
    ring->setRadialPosition(0.005);
    ring->setRadialDirection(0.5);
    ring->setLength(0.004);
    ring->setAxialMethod(QtRocket::AxialMethod::TOP);
    ring->setAxialOffset(0.03);
    const std::string text = ringTextOf(*ring);
    EXPECT_EQ(rktElementText(text, "Name"), "Ring");
    EXPECT_EQ(rktElementText(text, "RadialLoc"), "5.0");
    EXPECT_EQ(rktElementText(text, "RadialAngle"), "0.5");
    EXPECT_EQ(rktElementText(text, "Len"), "4.0");
    EXPECT_EQ(rktElementText(text, "Xb"), "30.0");
    EXPECT_EQ(rktElementText(text, "LocationMode"), "0");
    EXPECT_EQ(rktElementText(text, "SerialNo"), "1");
    EXPECT_EQ(rktElementText(text, "Material"), ring->getMaterial().getName());
    EXPECT_EQ(rktElementNumber(text, "Density"), ring->getMaterial().getDensity());
    EXPECT_EQ(rktElementText(text, "DensityType"), "0");
}

// A ring of automatic radii is written with the radii it has in its place: its parent's inner
// radius outside and, inside, the outer radius of the inner tube it holds.
TEST(CenteringRingDto, AnAutomaticRingIsWrittenWithTheRadiiItTakesFromItsPlace)
{
    BodyTube tube(0.3, 0.025, 0.001);
    tube.addChild(std::make_unique<QtRocket::InnerTube>()).setName("Mount");
    tube.addChild(std::make_unique<CenteringRing>()).setName("Ring");
    RockSimExportContext context;
    const std::string    ring = rktPartNamed(rktTextOf(BodyTubeDto(tube, context)), "Ring");
    ASSERT_NE(ring, "");
    EXPECT_NEAR(rktElementNumber(ring, "OD"), 48.0, 0.0001);
    EXPECT_NEAR(rktElementNumber(ring, "ID"), 19.0, 0.0001);
    EXPECT_EQ(rktElementText(ring, "UsageCode"), "0");
    // A ring is placed from the bottom by default: RockSim's mode 2.
    EXPECT_EQ(rktElementText(ring, "LocationMode"), "2");
}

}  // namespace

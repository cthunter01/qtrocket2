#include "QtRocket/figure3d/MaterialSubject.h"

#include <optional>

#include <gtest/gtest.h>

#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/util/Color.h"

// MaterialSubject: what the mode rules capture of a scene object's component.

namespace QtRocket
{
namespace
{

// A component's subject: its kind and its own figure colour, if any.
TEST(MaterialSubject, OfAComponent)
{
    BodyTube tube;
    EXPECT_EQ((MaterialSubject{.componentKind = ComponentKind::BODY_TUBE,
                               .figureColor   = std::nullopt,
                               .motor         = false}),
              MaterialSubject::ofComponent(tube));
    tube.setColor(Color{1, 2, 3});
    EXPECT_EQ((Color{1, 2, 3}), MaterialSubject::ofComponent(tube).figureColor);
}

// A motor's subject: its mount's kind and colour, as a motor (OpenRocket bug 116).
TEST(MaterialSubject, OfAMotor)
{
    InnerTube mount;
    mount.setColor(Color{4, 5, 6});
    const MaterialSubject motor = MaterialSubject::ofMotor(mount);
    EXPECT_EQ(ComponentKind::INNER_TUBE, motor.componentKind);
    EXPECT_EQ((Color{4, 5, 6}), motor.figureColor);
    EXPECT_TRUE(motor.motor);
}

// No component: no kind, no colour, no motor.
TEST(MaterialSubject, NoComponent)
{
    const MaterialSubject none;
    EXPECT_FALSE(none.componentKind.has_value());
    EXPECT_FALSE(none.figureColor.has_value());
    EXPECT_FALSE(none.motor);
}

}  // namespace
}  // namespace QtRocket

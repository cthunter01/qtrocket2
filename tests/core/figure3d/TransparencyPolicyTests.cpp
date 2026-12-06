#include "QtRocket/figure3d/TransparencyPolicy.h"

#include <gtest/gtest.h>

#include "QtRocket/figure3d/Material3D.h"
#include "QtRocket/figure3d/MaterialSubject.h"
#include "QtRocket/figure3d/RenderMode.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/Transition.h"

// Port of OpenRocket's TransparencyPolicyTest (swing/src/test/java/info/openrocket/swing/gui/
// figure3d/rendering/TransparencyPolicyTest.java), its five tests with their expectations and
// tolerance (EPSILON 1.0e-6f). Java's components are the subjects of new components here
// (MaterialSubject::ofComponent()), its null component the subject of no component. None of the
// five reaches a motor, so QtRocket's fix of OpenRocket bug 116 changes none of their
// expectations; the tests after them pin the fix.

namespace QtRocket
{
namespace
{

constexpr float kEpsilon = 1.0e-6F;

[[nodiscard]] MaterialSubject bodyTube()
{
    return MaterialSubject::ofComponent(BodyTube());
}

[[nodiscard]] MaterialSubject transition()
{
    return MaterialSubject::ofComponent(Transition());
}

[[nodiscard]] MaterialSubject noseCone()
{
    return MaterialSubject::ofComponent(NoseCone());
}

/// Java's appearanceWithOpacity().
[[nodiscard]] Material3D appearanceWithOpacity(float opacity)
{
    Material3D appearance;
    appearance.setOpacity(opacity);
    return appearance;
}

/// Java's configurationWithMode(): the configuration is neither copied nor moved, so it is set up
/// in place.
void configureMode(RenderingConfiguration& config, RenderMode mode)
{
    config.getDisplay().setMode(mode);
}

// Port of TransparencyPolicyTest.finishedModeUsesAppearanceOpacity
TEST(TransparencyPolicy, FinishedModeUsesAppearanceOpacity)
{
    RenderingConfiguration config;
    configureMode(config, RenderMode::FINISHED);
    const Material3D appearance = appearanceWithOpacity(0.42F);

    EXPECT_NEAR(0.42F, TransparencyPolicy::getEffectiveOpacity(bodyTube(), appearance, config),
                kEpsilon);
    EXPECT_NEAR(0.42F, TransparencyPolicy::getEffectiveOpacity(transition(), appearance, config),
                kEpsilon);
    EXPECT_NEAR(0.42F, TransparencyPolicy::getEffectiveOpacity(noseCone(), appearance, config),
                kEpsilon);
}

// Port of TransparencyPolicyTest.xrayModeUsesOneSharedComponentRule
TEST(TransparencyPolicy, XrayModeUsesOneSharedComponentRule)
{
    RenderingConfiguration config;
    configureMode(config, RenderMode::XRAY);
    config.getQuality().setXrayOpacity(0.15F);
    const Material3D appearance = appearanceWithOpacity(0.42F);

    EXPECT_NEAR(0.15F, TransparencyPolicy::getEffectiveOpacity(bodyTube(), appearance, config),
                kEpsilon);
    EXPECT_NEAR(0.15F, TransparencyPolicy::getEffectiveOpacity(transition(), appearance, config),
                kEpsilon);
    EXPECT_NEAR(1.0F, TransparencyPolicy::getEffectiveOpacity(noseCone(), appearance, config),
                kEpsilon);
    EXPECT_NEAR(1.0F,
                TransparencyPolicy::getEffectiveOpacity(MaterialSubject{}, appearance, config),
                kEpsilon);
}

// Port of TransparencyPolicyTest.unfinishedModeOnlyOverridesBodyTubes
TEST(TransparencyPolicy, UnfinishedModeOnlyOverridesBodyTubes)
{
    RenderingConfiguration config;
    configureMode(config, RenderMode::UNFINISHED);
    const Material3D appearance = appearanceWithOpacity(0.42F);

    EXPECT_NEAR(0.2F, TransparencyPolicy::getEffectiveOpacity(bodyTube(), appearance, config),
                kEpsilon);
    EXPECT_NEAR(0.42F, TransparencyPolicy::getEffectiveOpacity(transition(), appearance, config),
                kEpsilon);
    EXPECT_NEAR(0.42F, TransparencyPolicy::getEffectiveOpacity(noseCone(), appearance, config),
                kEpsilon);
}

// Port of TransparencyPolicyTest.bodyAndFigureClassificationsPreserveNoseConeException
TEST(TransparencyPolicy, BodyAndFigureClassificationsPreserveNoseConeException)
{
    EXPECT_TRUE(TransparencyPolicy::isFigureTransparentComponent(bodyTube()));
    EXPECT_TRUE(TransparencyPolicy::isFigureTransparentComponent(transition()));
    EXPECT_FALSE(TransparencyPolicy::isFigureTransparentComponent(noseCone()));

    EXPECT_TRUE(TransparencyPolicy::isTransparentBodyComponent(bodyTube()));
    EXPECT_TRUE(TransparencyPolicy::isTransparentBodyComponent(transition()));
    EXPECT_TRUE(TransparencyPolicy::isTransparentBodyComponent(noseCone()));
}

// Port of TransparencyPolicyTest.opacityIndependentTexturesUseAnOpaqueFragmentPass. Java's new
// Appearance3D(null, RenderStyle.TEXTURED) is a white material whose style is TEXTURED.
TEST(TransparencyPolicy, OpacityIndependentTexturesUseAnOpaqueFragmentPass)
{
    RenderingConfiguration config;
    configureMode(config, RenderMode::FINISHED);
    Material3D appearance;
    appearance.setRenderStyle(Material3D::RenderStyle::TEXTURED);
    appearance.setOpacity(0.42F);

    EXPECT_TRUE(
        TransparencyPolicy::mayProduceOpaqueTextureFragments(bodyTube(), appearance, config));

    appearance.setOpacityAffectsTexture(true);
    EXPECT_FALSE(
        TransparencyPolicy::mayProduceOpaqueTextureFragments(bodyTube(), appearance, config));

    appearance.setOpacityAffectsTexture(false);
    appearance.setOpacity(1.0F);
    EXPECT_FALSE(
        TransparencyPolicy::mayProduceOpaqueTextureFragments(bodyTube(), appearance, config));
}

// isTransparent() is an effective opacity below 1: an x-ray body tube, an unfinished one, a
// translucent paint; not an opaque one.
TEST(TransparencyPolicy, TransparentIsAnEffectiveOpacityBelowOne)
{
    RenderingConfiguration config;
    const Material3D       opaque = appearanceWithOpacity(1.0F);
    EXPECT_FALSE(TransparencyPolicy::isTransparent(bodyTube(), opaque, config));
    EXPECT_TRUE(
        TransparencyPolicy::isTransparent(bodyTube(), appearanceWithOpacity(0.99F), config));
    configureMode(config, RenderMode::UNFINISHED);
    EXPECT_TRUE(TransparencyPolicy::isTransparent(bodyTube(), opaque, config));
    EXPECT_FALSE(TransparencyPolicy::isTransparent(noseCone(), opaque, config));
    configureMode(config, RenderMode::XRAY);
    EXPECT_TRUE(TransparencyPolicy::isTransparent(transition(), opaque, config));
    EXPECT_FALSE(
        TransparencyPolicy::isTransparent(noseCone(), appearanceWithOpacity(0.5F), config));
}

/// Expects the motor @p motor at its own opacity in @p mode, never a class rule's.
void expectOwnOpacityIn(const MaterialSubject& motor, RenderMode mode)
{
    const Material3D       opaque = appearanceWithOpacity(1.0F);
    RenderingConfiguration config;
    configureMode(config, mode);
    EXPECT_EQ(1.0F, TransparencyPolicy::getEffectiveOpacity(motor, opaque, config));
    EXPECT_FALSE(TransparencyPolicy::isTransparent(motor, opaque, config));
    EXPECT_FALSE(TransparencyPolicy::mayProduceOpaqueTextureFragments(motor, opaque, config));
}

/// Expects the motor @p motor at its own opacity in every mode, and never a shell.
void expectOwnOpacityInEveryMode(const MaterialSubject& motor)
{
    expectOwnOpacityIn(motor, RenderMode::FINISHED);
    expectOwnOpacityIn(motor, RenderMode::UNFINISHED);
    expectOwnOpacityIn(motor, RenderMode::XRAY);
    EXPECT_FALSE(TransparencyPolicy::isFigureTransparentComponent(motor));
    EXPECT_FALSE(TransparencyPolicy::isTransparentBodyComponent(motor));
}

// OpenRocket bug 116: a motor's object belongs to its mount, but no class rule of the mount
// applies to it. Java gives a motor in a body tube 0.2 in "3D Unfinished" and 0.1 in "3D Figure"
// (and one in a transition 0.1 there); QtRocket the motor's own opacity in every mode.
TEST(TransparencyPolicy, AMotorKeepsItsOwnOpacityInEveryMode)
{
    expectOwnOpacityInEveryMode(MaterialSubject::ofMotor(BodyTube()));
    expectOwnOpacityInEveryMode(MaterialSubject::ofMotor(Transition()));
    expectOwnOpacityInEveryMode(MaterialSubject::ofMotor(InnerTube()));
}

// Bug 116, continued: a translucent motor material keeps its own opacity in "3D Unfinished" too
// (never the body tube's 0.2), and in "3D Figure" it is opaque (no x-ray opacity), as any
// non-figure-transparent object.
TEST(TransparencyPolicy, ATranslucentMotorFollowsItsOwnMaterial)
{
    const MaterialSubject  motor       = MaterialSubject::ofMotor(BodyTube());
    const Material3D       translucent = appearanceWithOpacity(0.5F);
    RenderingConfiguration config;
    configureMode(config, RenderMode::UNFINISHED);
    EXPECT_EQ(0.5F, TransparencyPolicy::getEffectiveOpacity(motor, translucent, config));
    configureMode(config, RenderMode::XRAY);
    EXPECT_EQ(1.0F, TransparencyPolicy::getEffectiveOpacity(motor, translucent, config));
}

// The classes Java's instanceof tests name: only a body tube and a transition are x-ray
// transparent, a nose cone is a body shell too, and an inner tube is neither.
TEST(TransparencyPolicy, OnlyBodyComponentsAreShells)
{
    const MaterialSubject innerTube = MaterialSubject::ofComponent(InnerTube());
    EXPECT_FALSE(TransparencyPolicy::isFigureTransparentComponent(innerTube));
    EXPECT_FALSE(TransparencyPolicy::isTransparentBodyComponent(innerTube));
    EXPECT_FALSE(TransparencyPolicy::isFigureTransparentComponent(MaterialSubject{}));
    EXPECT_FALSE(TransparencyPolicy::isTransparentBodyComponent(MaterialSubject{}));
    EXPECT_EQ(MaterialSubject::ofComponent(BodyTube()).componentKind, ComponentKind::BODY_TUBE);
}

}  // namespace
}  // namespace QtRocket

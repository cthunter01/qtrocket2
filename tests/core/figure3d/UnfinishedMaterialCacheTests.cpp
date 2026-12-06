#include "QtRocket/figure3d/UnfinishedMaterialCache.h"

#include <gtest/gtest.h>

#include "QtRocket/figure3d/Material3D.h"
#include "QtRocket/figure3d/Material3DFactory.h"
#include "QtRocket/figure3d/TextureSource.h"
#include "QtRocket/rocket/ComponentKind.h"

// UnfinishedMaterialCache: the class defaults of "3D Unfinished", made once per class
// (DefaultMaterialBinder.unfinishedAppearanceCache, DefaultMaterialBinder.java:42, 58-62).

namespace QtRocket
{
namespace
{

/// A texture check that counts how often it is asked and answers @p loads.
class CountingTextureCheck
{
public:
    explicit CountingTextureCheck(bool loads = true) : m_loads{loads} { }

    [[nodiscard]] Material3DFactory::TextureLoadCheck check()
    {
        return [this](const TextureSource&) {
            ++m_calls;
            return m_loads;
        };
    }

    [[nodiscard]] int calls() const noexcept { return m_calls; }

private:
    bool m_loads;
    int  m_calls{0};
};

// The first call for a class makes its default (createDefaultFrom(kind)) and asks the texture
// check; the next ones give the same material without asking again.
TEST(UnfinishedMaterialCache, MakesEachClassDefaultOnce)
{
    CountingTextureCheck    loads;
    UnfinishedMaterialCache cache{loads.check()};
    EXPECT_EQ(0U, cache.size());

    const Material3D& tube = cache.materialFor(ComponentKind::BODY_TUBE);
    EXPECT_EQ(Material3DFactory::createDefaultFrom(ComponentKind::BODY_TUBE), tube);
    EXPECT_EQ(1, loads.calls());  // the spiral-wound tube's image
    EXPECT_EQ(&tube, &cache.materialFor(ComponentKind::BODY_TUBE));
    EXPECT_EQ(1, loads.calls());
    EXPECT_EQ(1U, cache.size());

    // Another class: its own default; the first one's reference stays valid.
    const Material3D& fins = cache.materialFor(ComponentKind::TRAPEZOID_FIN_SET);
    EXPECT_EQ(Material3DFactory::createDefaultFrom(ComponentKind::TRAPEZOID_FIN_SET), fins);
    EXPECT_EQ(2, loads.calls());  // balsa
    EXPECT_EQ(2U, cache.size());
    EXPECT_EQ(&tube, &cache.materialFor(ComponentKind::BODY_TUBE));
}

// What the check answered at the first call stays: a default whose image did not load stays SOLID,
// as Java's cached Appearance3D.
TEST(UnfinishedMaterialCache, KeepsTheFirstAnswerOfTheTextureCheck)
{
    CountingTextureCheck    loads{false};
    UnfinishedMaterialCache cache{loads.check()};
    EXPECT_EQ(Material3D::RenderStyle::SOLID,
              cache.materialFor(ComponentKind::BODY_TUBE).getStyle());
    EXPECT_EQ(Material3D::RenderStyle::SOLID,
              cache.materialFor(ComponentKind::BODY_TUBE).getStyle());
    EXPECT_EQ(1, loads.calls());
}

// Without a check every image loads: the body tube's default is TEXTURED.
TEST(UnfinishedMaterialCache, WithoutACheckEveryImageLoads)
{
    UnfinishedMaterialCache cache;
    EXPECT_EQ(Material3D::RenderStyle::TEXTURED,
              cache.materialFor(ComponentKind::BODY_TUBE).getStyle());
}

// clear() (Java's cleanup()) forgets the defaults: the next call makes the class default again.
TEST(UnfinishedMaterialCache, ClearForgetsTheDefaults)
{
    CountingTextureCheck    loads;
    UnfinishedMaterialCache cache{loads.check()};
    static_cast<void>(cache.materialFor(ComponentKind::BODY_TUBE));
    cache.clear();
    EXPECT_EQ(0U, cache.size());
    EXPECT_EQ(Material3DFactory::createDefaultFrom(ComponentKind::BODY_TUBE),
              cache.materialFor(ComponentKind::BODY_TUBE));
    EXPECT_EQ(2, loads.calls());
}

}  // namespace
}  // namespace QtRocket

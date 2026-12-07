#include "QtRocket/figure3d/CaretsPassState.h"

#include <algorithm>
#include <limits>
#include <optional>
#include <vector>

#include "QtRocket/figure3d/CGCaretGenerator.h"
#include "QtRocket/figure3d/CPCaretGenerator.h"
#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/RenderingConstants.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/figure3d/VectorUtils.h"
#include "QtRocket/figure3d/VisualEffectsSettings.h"
#include "QtRocket/mass/MassCalculator.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket
{

namespace
{

/// VectorUtils.coordinateToVector3f(coordinate).mul(RenderingConstants.WORLD_SCALE) when
/// @p coordinate has no NaN and its weight exceeds @p minWeight, else none (the conditions of
/// CaretsPass.setPositions()).
[[nodiscard]] std::optional<Vector3f> caretPosition(const Coordinate& coordinate, double minWeight)
{
    if (!coordinate.isNaN() && coordinate.weight > minWeight)
    {
        Vector3f position = VectorUtils::coordinateToVector3f(coordinate);
        position.mul(RenderingConstants::kWorldScale);
        return position;
    }
    return std::nullopt;
}

}  // namespace

CaretsPassState::CaretsPassState(RenderQuality quality)
  : m_quality{quality},
    m_cgMesh{CGCaretGenerator::create(quality)},
    m_cpMesh{CPCaretGenerator::create(quality)}
{
}

const Mesh& CaretsPassState::mesh(Caret caret) const noexcept
{
    return caret == Caret::CP ? m_cpMesh : m_cgMesh;
}

void CaretsPassState::setPositions(const Coordinate& cg, const Coordinate& cp)
{
    m_cgPosition = caretPosition(cg, MassCalculator::kMinMass);
    m_cpPosition = caretPosition(cp, MathUtil::kEpsilon);
}

void CaretsPassState::setPositionsOfDesign(const Coordinate& cg, const Coordinate& cp,
                                           double length)
{
    if (length > 0.0)
    {
        setPositions(cg, cp);
    }
    else
    {
        const Coordinate invalidPosition(std::numeric_limits<double>::quiet_NaN(),
                                         std::numeric_limits<double>::quiet_NaN());
        setPositions(invalidPosition, invalidPosition);
    }
}

std::vector<CaretsPassState::Draw> CaretsPassState::draws() const
{
    std::vector<Draw> out;
    if (m_cgPosition.has_value())
    {
        out.push_back(Draw{.caret = Caret::CG, .center = *m_cgPosition});
    }
    if (m_cpPosition.has_value())
    {
        out.push_back(Draw{.caret = Caret::CP, .center = *m_cpPosition});
    }
    return out;
}

void CaretsPassState::resize(int /*width*/, int height) noexcept
{
    m_viewportHeight = std::max(1, height);
}

void CaretsPassState::setDisplayScale(float displayScale) noexcept
{
    m_displayScale = displayScale > 0.0F ? displayScale : 1.0F;
}

float CaretsPassState::fixedScaleFactor() const noexcept
{
    return kFixedScreenScale * m_displayScale;
}

CaretsPassState::FrameUniforms CaretsPassState::frameUniforms(
    const VisualEffectsSettings& effects) const noexcept
{
    return FrameUniforms{.scaleWithView    = effects.isCaretScaleWithView() ? 1.0F : 0.0F,
                         .fixedScaleFactor = fixedScaleFactor(),
                         .viewportHeight   = static_cast<float>(m_viewportHeight)};
}

}  // namespace QtRocket

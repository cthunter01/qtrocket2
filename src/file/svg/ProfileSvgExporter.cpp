#include "QtRocket/file/svg/ProfileSvgExporter.h"

#include <cmath>
#include <cstddef>
#include <limits>
#include <optional>
#include <vector>

#include "QtRocket/file/svg/SvgBuilder.h"
#include "QtRocket/file/svg/SvgExportOptions.h"
#include "QtRocket/rocket/SymmetricComponent.h"
#include "QtRocket/rocket/Transition.h"
#include "QtRocket/util/BoundingBox.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket
{

namespace
{

/// The tolerance within which the fore and the aft radius make a constant radius.
constexpr double kConstantRadiusTolerance = 1e-9;
/// Millimetres per metre.
constexpr double kMillimetresPerMetre = 1000.0;

/// Java's isConstantRadius(): the aft and the fore radius equal within 1e-9.
[[nodiscard]] bool isConstantRadius(const SymmetricComponent& component)
{
    // Java reads the aft radius first (MathUtil.equals(getAftRadius(), getForeRadius(), 1e-9)).
    const double aftRadius = component.getAftRadius();
    return MathUtil::equals(aftRadius, component.getForeRadius(), kConstantRadiusTolerance);
}

/// Java's computeSegments(): about one segment per 0.5 mm of length, between 100 and 500.
[[nodiscard]] int computeSegments(const SymmetricComponent& component)
{
    const double lengthMm = component.getLength() * kMillimetresPerMetre;
    const int    target =
        MathUtil::javaIntCast(std::ceil(lengthMm / ProfileSvgExporter::kTargetSegmentLengthMm));
    if (target < ProfileSvgExporter::kMinSegments)
    {
        return ProfileSvgExporter::kMinSegments;
    }
    if (target > ProfileSvgExporter::kMaxSegments)
    {
        return ProfileSvgExporter::kMaxSegments;
    }
    return target;
}

/// A rectangle from (@p left, @p top) to (@p right, @p bottom), as Java writes it: top left, top
/// right, bottom right, bottom left and top left again.
[[nodiscard]] std::vector<Coordinate> rectangle(double left, double top, double right,
                                                double bottom)
{
    return {Coordinate{left, top}, Coordinate{right, top}, Coordinate{right, bottom},
            Coordinate{left, bottom}, Coordinate{left, top}};
}

/// Java's sampleClosed(): the closed outline of @p component at the origin.
[[nodiscard]] std::vector<Coordinate> sampleClosed(const SymmetricComponent& component,
                                                   double originX, double originY)
{
    const double length = component.getLength();

    // Optimize for constant-radius components: draw perfect rectangle with 4 points
    if (isConstantRadius(component))
    {
        const double radius = component.getRadius(0.0);
        return rectangle(originX, originY + radius, originX + length, originY - radius);
    }

    // Variable radius: sample many points
    const int           segments = computeSegments(component);
    const auto          count    = static_cast<std::size_t>(segments);
    const auto          divisor  = static_cast<double>(segments);
    std::vector<double> radii(count + 1);
    for (std::size_t i = 0; i <= count; i++)
    {
        const double x = (length * static_cast<double>(i)) / divisor;
        radii[i]       = component.getRadius(x);
    }

    // Build points in traversal order: top forward, then bottom backward, then close
    std::vector<Coordinate> points;
    points.reserve((2 * count) + 3);

    // Top edge: forward from 0 to length
    for (std::size_t i = 0; i <= count; i++)
    {
        const double x = (length * static_cast<double>(i)) / divisor;
        points.emplace_back(originX + x, originY + radii[i]);
    }

    // Bottom edge: backward from length to 0 (reuse radii with inverted y)
    for (std::size_t i = count + 1; i-- > 0;)
    {
        const double x = (length * static_cast<double>(i)) / divisor;
        points.emplace_back(originX + x, originY - radii[i]);
    }

    // Close path by repeating first point
    const Coordinate first = points.front();
    points.emplace_back(first.x, first.y);
    return points;
}

/// Java's drawShoulders(): the fore shoulder to the left of the origin, the aft shoulder to the
/// right of the profile, each as a rectangle of its radius when its length is above 0.
void drawShoulders(const Transition& transition, SvgBuilder& builder, double originX,
                   double originY, const SvgExportOptions& options)
{
    const double transitionLength = transition.getLength();

    // Draw fore shoulder (extends backward from front)
    if (transition.getForeShoulderLength() > 0)
    {
        const double foreShoulderLength = transition.getForeShoulderLength();
        const double foreShoulderRadius = transition.getForeShoulderRadius();
        const double foreShoulderX      = originX - foreShoulderLength;

        const std::vector<Coordinate> foreShoulderPath = rectangle(
            foreShoulderX, originY + foreShoulderRadius, originX, originY - foreShoulderRadius);
        builder.addPath(foreShoulderPath, std::nullopt, options.getStrokeColor(),
                        options.getStrokeWidthMm());
    }

    // Draw aft shoulder (extends forward from back)
    if (transition.getAftShoulderLength() > 0)
    {
        const double aftShoulderLength = transition.getAftShoulderLength();
        const double aftShoulderRadius = transition.getAftShoulderRadius();
        const double aftShoulderX      = originX + transitionLength;
        const double aftShoulderEndX   = aftShoulderX + aftShoulderLength;

        const std::vector<Coordinate> aftShoulderPath =
            rectangle(aftShoulderX, originY + aftShoulderRadius, aftShoulderEndX,
                      originY - aftShoulderRadius);
        builder.addPath(aftShoulderPath, std::nullopt, options.getStrokeColor(),
                        options.getStrokeWidthMm());
    }
}

}  // namespace

// ---- Bounds

ProfileSvgExporter::Bounds::Bounds(const BoundingBox& box) noexcept
  : m_minX{box.min().x}, m_minY{box.min().y}, m_maxX{box.max().x}, m_maxY{box.max().y}
{
}

void ProfileSvgExporter::Bounds::include(double x, double y) noexcept
{
    // Java's comparisons as they are written: a NaN leaves a bound as it is.
    // NOLINTNEXTLINE(readability-use-std-min-max): Java's if, kept for its NaN and signed zeros
    if (x < m_minX)
    {
        m_minX = x;
    }
    // NOLINTNEXTLINE(readability-use-std-min-max): see above
    if (y < m_minY)
    {
        m_minY = y;
    }
    // NOLINTNEXTLINE(readability-use-std-min-max): see above
    if (x > m_maxX)
    {
        m_maxX = x;
    }
    // NOLINTNEXTLINE(readability-use-std-min-max): see above
    if (y > m_maxY)
    {
        m_maxY = y;
    }
}

double ProfileSvgExporter::Bounds::getWidth() const noexcept
{
    return (m_maxX == -std::numeric_limits<double>::max()) ? 0 : (m_maxX - m_minX);
}

double ProfileSvgExporter::Bounds::getHeight() const noexcept
{
    return (m_maxY == -std::numeric_limits<double>::max()) ? 0 : (m_maxY - m_minY);
}

double ProfileSvgExporter::Bounds::getMaxAbsY() const noexcept
{
    if (m_maxY == -std::numeric_limits<double>::max() ||
        m_minY == std::numeric_limits<double>::max())
    {
        return 0;
    }
    return MathUtil::javaMax(std::abs(m_maxY), std::abs(m_minY));
}

double ProfileSvgExporter::Bounds::getMinX() const noexcept
{
    return (m_minX == std::numeric_limits<double>::max()) ? 0 : m_minX;
}

// ---- ProfileSvgExporter

ProfileSvgExporter::Bounds ProfileSvgExporter::calculateBounds(const SymmetricComponent& component)
{
    const BoundingBox box = component.getInstanceBoundingBox();
    Bounds            bounds{box};

    // Include shoulders if this is a transition
    if (const auto* const transition = dynamic_cast<const Transition*>(&component))
    {
        const double transitionLength = transition->getLength();

        // Fore shoulder extends backward (negative X)
        if (transition->getForeShoulderLength() > 0)
        {
            const double foreShoulderLength = transition->getForeShoulderLength();
            const double foreShoulderRadius = transition->getForeShoulderRadius();
            bounds.include(-foreShoulderLength, foreShoulderRadius);
            bounds.include(-foreShoulderLength, -foreShoulderRadius);
        }

        // Aft shoulder extends forward (positive X)
        if (transition->getAftShoulderLength() > 0)
        {
            const double aftShoulderLength = transition->getAftShoulderLength();
            const double aftShoulderRadius = transition->getAftShoulderRadius();
            bounds.include(transitionLength + aftShoulderLength, aftShoulderRadius);
            bounds.include(transitionLength + aftShoulderLength, -aftShoulderRadius);
        }
    }

    return bounds;
}

void ProfileSvgExporter::drawClosedProfile(const SymmetricComponent& component, SvgBuilder& builder,
                                           double originX, double originY,
                                           const SvgExportOptions& options)
{
    builder.addPath(sampleClosed(component, originX, originY), std::nullopt,
                    options.getStrokeColor(), options.getStrokeWidthMm());

    // Draw shoulders if this is a transition
    if (const auto* const transition = dynamic_cast<const Transition*>(&component))
    {
        drawShoulders(*transition, builder, originX, originY, options);
    }
}

}  // namespace QtRocket

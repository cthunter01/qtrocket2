#pragma once

#include <span>
#include <vector>

#include "QtRocket/simulation/montecarlo/LandingPoint.h"

namespace QtRocket
{

/// Descriptive landing-dispersion statistics in the horizontal plane (OpenRocket's
/// simulation/montecarlo/DispersionStatistics): of the landing points of one landing body (what
/// MonteCarloResult::getLandingPoints() gives), the sample mean, the sample covariance, the
/// principal axes of the covariance (the covariance ellipses) and the empirical containment radii
/// about the mean. What the results dialog's landing chart and summary, and the Monte Carlo
/// report, show.
///
/// The computation is Java's, operation for operation, in double precision:
/// - the means: the eastward and northward displacements summed in the points' order, each sum
///   divided by the count;
/// - the covariances: the products of the deviations from the means summed in the points' order,
///   divided by the count less one (by 1 for a single point: Java's denominator);
/// - the principal axes: the trace and Math.hypot(covEE - covNN, 2 covEN) give the variances
///   along the major and minor axes, max(0, (trace +- discriminant) / 2) (Java's Math.max: a
///   rounding below zero gives +0), and the major axis' angle is 0.5 atan2(2 covEN, covEE -
///   covNN), counter-clockwise from east;
/// - the containment radii: the distances of the points from the mean (Math.hypot) sorted
///   ascending (Java's Double.compareTo order), and the radius of a probability p the one of rank
///   ceil(p n) (nearest rank, the smallest radius for a tiny p): an empirical quantile, not a
///   Gaussian one;
/// - the bearings: clockwise from north, in [0, 2 pi), through Java's normalisation
///   ((b % 2 pi) + 2 pi) % 2 pi (std::fmod is Java's floating-point %: both exact).
/// The covariance ellipses describe the data; they guarantee no coverage when the landing cloud
/// is not Gaussian. The points are taken as they are: Java filters no NaN or infinity here (its
/// callers give the points of landed bodies).
///
/// Accuracy (O-M7-10): the means and the covariances are the results of + - * / alone and equal
/// Java's bit for bit; a value that goes through hypot, atan2, cos or sin (the ranges, the
/// bearings, the radii, the ellipses' axes and angle) uses the C++ library's function, which may
/// differ from Java's StrictMath (fdlibm) in the last bit on some platforms. The tests pin those
/// within a relative 1e-12.
///
/// An immutable value. Deviations from OpenRocket:
/// - Java's IllegalArgumentExceptions (no landing point, a probability outside (0, 1], a sigma
///   that is negative or not finite) are programming errors here (BugError, with Java's
///   messages): every caller checks first, as Java's do (the dialog and the report skip a body
///   without landing points), and the probabilities and sigmas are the callers' constants.
/// - The points are a span (Java: a List).
class DispersionStatistics
{
public:
    /// A covariance ellipse in data coordinates (Java's record DispersionEllipse): its centre, the
    /// lengths of its semi-axes, and the angle of its major axis, counter-clockwise from east,
    /// in radians.
    struct DispersionEllipse
    {
        /// The eastward displacement of the centre from the pad, m.
        double centerEast{0.0};
        /// The northward displacement of the centre from the pad, m.
        double centerNorth{0.0};
        /// The length of the semi-major axis, m.
        double semiMajor{0.0};
        /// The length of the semi-minor axis, m.
        double semiMinor{0.0};
        /// The angle of the major axis, counter-clockwise from east, in radians.
        double angle{0.0};
    };

    /// The statistics of @p points (Java: from()).
    /// @throws BugError "At least one landing point is required" when @p points is empty
    [[nodiscard]] static DispersionStatistics from(std::span<const LandingPoint> points);

    /// How many points there are.
    [[nodiscard]] int getSampleCount() const noexcept { return m_sampleCount; }

    /// The mean eastward displacement from the pad, m.
    [[nodiscard]] double getMeanEast() const noexcept { return m_meanEast; }

    /// The mean northward displacement from the pad, m.
    [[nodiscard]] double getMeanNorth() const noexcept { return m_meanNorth; }

    /// The distance of the mean from the pad, m: Math.hypot(meanEast, meanNorth).
    [[nodiscard]] double getMeanRangeFromPad() const noexcept;

    /// The bearing of the mean from the pad, clockwise from north in radians, in [0, 2 pi).
    [[nodiscard]] double getMeanBearing() const noexcept;

    /// The sample variance of the eastward displacements, m^2.
    [[nodiscard]] double getCovarianceEastEast() const noexcept { return m_covarianceEastEast; }

    /// The sample variance of the northward displacements, m^2.
    [[nodiscard]] double getCovarianceNorthNorth() const noexcept { return m_covarianceNorthNorth; }

    /// The sample covariance of the eastward and northward displacements, m^2.
    [[nodiscard]] double getCovarianceEastNorth() const noexcept { return m_covarianceEastNorth; }

    /// The empirical nearest-rank containment radius about the mean of @p probability, the
    /// desired fraction of the points, in (0, 1]: the distance from the mean of rank
    /// max(1, ceil(probability * count)), m.
    /// @throws BugError "Probability must be in the range (0, 1]" when @p probability is not
    ///         above 0 (NaN included) or above 1
    [[nodiscard]] double getContainmentRadius(double probability) const;

    /// The covariance ellipse at @p sigma standard deviations (a Mahalanobis level): centred on
    /// the mean, its semi-axes sigma times the square roots of the major and minor variances (a
    /// sigma of -0 gives -0 lengths, as in Java), at the major axis' angle.
    /// @throws BugError "Sigma must be finite and non-negative" when @p sigma is not finite or
    ///         is below 0
    [[nodiscard]] DispersionEllipse getEllipse(double sigma) const;

    /// The bearing of the major axis, clockwise from north in radians, in [0, 2 pi): of the
    /// direction (cos angle, sin angle) of the ellipses' angle.
    [[nodiscard]] double getMajorAxisBearing() const noexcept;

private:
    explicit DispersionStatistics(std::span<const LandingPoint> points);

    int                 m_sampleCount{0};
    double              m_meanEast{0.0};
    double              m_meanNorth{0.0};
    double              m_covarianceEastEast{0.0};
    double              m_covarianceNorthNorth{0.0};
    double              m_covarianceEastNorth{0.0};
    double              m_majorVariance{0.0};
    double              m_minorVariance{0.0};
    double              m_majorAxisAngle{0.0};
    std::vector<double> m_distancesFromMean;
};

}  // namespace QtRocket

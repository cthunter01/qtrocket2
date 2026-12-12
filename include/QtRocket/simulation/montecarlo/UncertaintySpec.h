#pragma once

#include "QtRocket/simulation/montecarlo/MonteCarloDistribution.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

/// The distribution and the spread with which one uncertain parameter is sampled (OpenRocket's
/// simulation/montecarlo/UncertaintySpec, a Java record): the spread is one standard deviation
/// for a normal distribution, the symmetric half-range for a uniform one, or the standard
/// deviation of the log-multiplier for a log-normal one, in the parameter's SI units (a
/// fraction for a relative parameter).
///
/// An immutable value: the spread is finite and not negative (-0 included, as Java's
/// "spread < 0" lets it pass). A spread of 0 samples nothing (MonteCarloSettings drops such an
/// uncertainty).
///
/// Deviation: Java's compact constructor throws IllegalArgumentException for a spread that is
/// not finite or negative, which the .ork reader catches. Here that is a programming error of
/// the constructor (BugError): input that may be wrong (a file, a field) goes through create()
/// or isValidSpread() first.
class UncertaintySpec
{
public:
    /// Java's NONE: NORMAL with the spread 0, the uncertainty of a parameter that does not vary.
    [[nodiscard]] static UncertaintySpec none();

    /// An uncertainty of @p distribution with @p spread. Throws BugError when @p spread is not
    /// finite or negative (see the class comment).
    UncertaintySpec(MonteCarloDistribution distribution, double spread);

    /// The uncertainty of @p distribution with @p spread, or the failure INVALID_ARGUMENT with
    /// Java's message "Uncertainty spread must be finite and non-negative" when @p spread is not
    /// finite or negative (what Java's constructor throws).
    [[nodiscard]] static Result<UncertaintySpec> create(MonteCarloDistribution distribution,
                                                        double                 spread);

    /// Whether @p spread is a valid spread: finite and not negative (-0 is valid).
    [[nodiscard]] static bool isValidSpread(double spread) noexcept;

    /// The record accessor distribution().
    [[nodiscard]] MonteCarloDistribution distribution() const noexcept { return m_distribution; }

    /// The record accessor spread().
    [[nodiscard]] double spread() const noexcept { return m_spread; }

    /// The record's equals(): the same distribution and spreads equal under Double.compare, so
    /// 0 and -0 differ (a spread is never NaN).
    [[nodiscard]] bool operator==(const UncertaintySpec& other) const noexcept;

private:
    MonteCarloDistribution m_distribution;
    double                 m_spread;
};

}  // namespace QtRocket

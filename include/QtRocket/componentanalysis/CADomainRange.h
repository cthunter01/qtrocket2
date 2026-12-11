#pragma once

namespace QtRocket
{

class CADomainDataType;

/// The range a user sets for a sweep of one domain type of the component analysis: its lowest and
/// highest value and its step, in SI units, as the Plot/Export tab's Minimum, Maximum and Step
/// size spinners edit them (OpenRocket's ComponentAnalysisPlotExportPanel.updateModels(): three
/// DoubleModels over the domain type's min, max and delta). A plain value; the component analysis
/// dialog's session keeps one per domain type, so that a reopened dialog shows the last range.
///
/// The bounds are those of Java's models with OpenRocket bug 130 fixed: the minimum lies between
/// the domain type's default minimum and the current maximum, the maximum between the current
/// minimum and the type's default maximum, and the step is at least the type's smallest step
/// (CADomainDataType::getMinDelta()), without an upper bound. In Java the first two bounds are the
/// values a user wrote into the static domain types before (CADomainDataType's setMin() and
/// setMax()), so a narrowed range can only narrow further; here they are the constant defaults
/// of CADomainDataType, and a narrowed range can be widened again.
///
/// A setter clamps its value into those bounds, as Java's DoubleModel.setValue() does. A NaN
/// leaves the range as it is (Java would store it; a spin box never gives one).
class CADomainRange
{
public:
    /// The default range of @p type: getMin(), getMax() and getDelta() of the domain type.
    explicit CADomainRange(const CADomainDataType& type) noexcept;

    [[nodiscard]] const CADomainDataType& getType() const noexcept { return *m_type; }

    [[nodiscard]] double getMin() const noexcept { return m_min; }
    [[nodiscard]] double getMax() const noexcept { return m_max; }
    [[nodiscard]] double getDelta() const noexcept { return m_delta; }

    /// Sets the lowest value, clamped to [the type's default minimum, getMax()].
    void setMin(double min) noexcept;
    /// Sets the highest value, clamped to [getMin(), the type's default maximum].
    void setMax(double max) noexcept;
    /// Sets the step, raised to at least the type's smallest step.
    void setDelta(double delta) noexcept;

    /// Back to the type's default range (Java's tests restore the statics so).
    void reset() noexcept;

    /// The same type and the same values.
    [[nodiscard]] bool operator==(const CADomainRange& other) const noexcept = default;

private:
    const CADomainDataType* m_type;
    double                  m_min;
    double                  m_max;
    double                  m_delta;
};

}  // namespace QtRocket

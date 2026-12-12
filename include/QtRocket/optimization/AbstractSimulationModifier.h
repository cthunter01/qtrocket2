#pragma once

#include <string>

#include "QtRocket/optimization/SimulationModifier.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Signal.h"

namespace QtRocket
{

class Simulation;

/// The shared part of the simulation modifiers (OpenRocket's
/// optimization/rocketoptimization/modifiers/AbstractSimulationModifier): the texts, the related
/// component, the unit group, the range and the scaling. A subclass implements
/// getCurrentSIValue() and modify() (GenericModifier does both from a getter and a setter).
///
/// The range starts as [0, 1]. setMinValue() raises the maximum to a new minimum above it, and
/// setMaxValue() lowers the minimum to a new maximum below it; a new value within
/// MathUtil::equals() of the old one (a relative 1e-8) changes nothing and emits nothing, any
/// other emits changed().
///
/// Scaling: a range whose ends are equal within MathUtil::equals() is singular; there a value
/// scales to 0 below the minimum, 1 above the maximum and 0.5 otherwise, and every scaled value
/// stands for the minimum (MathUtil::map() of a singular destination). Otherwise
/// MathUtil::map() maps linearly in both directions.
///
/// equals(): the same object, or the same dynamic class (Java: getClass()), name, description,
/// related component (its kind and id) and unit group.
///
/// Not copyable or movable: the GUI and the rocket optimization function share a modifier through
/// a std::shared_ptr.
class AbstractSimulationModifier : public SimulationModifier
{
public:
    AbstractSimulationModifier(const AbstractSimulationModifier&)            = delete;
    AbstractSimulationModifier(AbstractSimulationModifier&&)                 = delete;
    AbstractSimulationModifier& operator=(const AbstractSimulationModifier&) = delete;
    AbstractSimulationModifier& operator=(AbstractSimulationModifier&&)      = delete;
    ~AbstractSimulationModifier() override                                   = default;

    [[nodiscard]] const std::string& getName() const override { return m_texts.name; }
    [[nodiscard]] const std::string& getNameKey() const override { return m_texts.nameKey; }
    [[nodiscard]] const std::string& getDescription() const override { return m_texts.description; }
    [[nodiscard]] const std::string& getDescriptionKey() const override
    {
        return m_texts.descriptionKey;
    }
    [[nodiscard]] const RelatedComponent& getRelatedComponent() const override
    {
        return m_relatedComponent;
    }

    /// getCurrentSIValue() scaled (see the class comment).
    [[nodiscard]] Result<double> getCurrentScaledValue(const Simulation& simulation) const override;

    /// Does nothing (Java's default).
    [[nodiscard]] Result<void> initialize(Simulation& simulation) const override;

    [[nodiscard]] double getMinValue() const override { return m_minValue; }

    /// Sets the minimum (see the class comment).
    void setMinValue(double value) override;

    [[nodiscard]] double getMaxValue() const override { return m_maxValue; }

    /// Sets the maximum (see the class comment).
    void setMaxValue(double value) override;

    [[nodiscard]] UnitGroupId getUnitGroup() const override { return m_unitGroup; }

    /// See the class comment.
    [[nodiscard]] bool equals(const SimulationModifier& other) const override;

    [[nodiscard]] Signal<>& changed() override { return m_changed; }

protected:
    /// A modifier with @p texts, of the component @p relatedComponent, whose values are of
    /// @p unitGroup, with the range [0, 1].
    AbstractSimulationModifier(Texts texts, RelatedComponent relatedComponent,
                               UnitGroupId unitGroup);

    /// @p value (in SI units) scaled to the range (see the class comment).
    [[nodiscard]] double toScaledValue(double value) const;

    /// The SI value that the scaled @p value stands for.
    [[nodiscard]] double toBaseValue(double value) const;

    /// Emits changed().
    void fireChangeEvent() { m_changed.emit(); }

private:
    Texts            m_texts;
    RelatedComponent m_relatedComponent;
    UnitGroupId      m_unitGroup;
    double           m_minValue{0.0};
    double           m_maxValue{1.0};
    Signal<>         m_changed;
};

}  // namespace QtRocket

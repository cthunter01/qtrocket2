#include "QtRocket/componentanalysis/CAParameters.h"

#include <source_location>

#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/util/Signal.h"

namespace QtRocket
{

CAParameters::CAParameters(const Rocket& rocket, double initialTheta,
                           const Preferences& preferences)
  : m_rocket(&rocket), m_initialTheta(initialTheta)  // Java: the theta setTheta() stored
{
    // Nothing is connected yet, so the setters announce to nobody.
    setTheta(initialTheta);
    setAOA(0);
    setMach(preferences.getDefaultMach());
    setRollRate(0);
}

// OpenRocket bug 128: Java's clone() shares the listeners (and the Mutable) with the original; a
// copy has neither the connections nor the original's later immutability.
CAParameters::CAParameters(const CAParameters& other)
  : m_mutable(other.m_mutable),
    m_rocket(other.m_rocket),
    m_theta(other.m_theta),
    m_initialTheta(other.m_initialTheta),
    m_aoa(other.m_aoa),
    m_mach(other.m_mach),
    m_rollRate(other.m_rollRate),
    m_thetaUnit(other.m_thetaUnit),
    m_aoaUnit(other.m_aoaUnit),
    m_machUnit(other.m_machUnit),
    m_rollRateUnit(other.m_rollRateUnit)
{
}

void CAParameters::setTheta(double theta, std::source_location where)
{
    m_mutable.check(where);
    m_theta = theta;
    announce(m_thetaChanged, theta);
}

void CAParameters::setAOA(double aoa, std::source_location where)
{
    m_mutable.check(where);
    m_aoa = aoa;
    announce(m_aoaChanged, aoa);
}

void CAParameters::setMach(double mach, std::source_location where)
{
    m_mutable.check(where);
    m_mach = mach;
    announce(m_machChanged, mach);
}

void CAParameters::setRollRate(double rollRate, std::source_location where)
{
    m_mutable.check(where);
    m_rollRate = rollRate;
    announce(m_rollRateChanged, rollRate);
}

const FlightConfiguration& CAParameters::getSelectedConfiguration() const
{
    return m_rocket->getSelectedConfiguration();
}

void CAParameters::announce(const Signal<double>& parameterChanged, double value) const
{
    parameterChanged.emit(value);
    m_changed.emit();
}

}  // namespace QtRocket

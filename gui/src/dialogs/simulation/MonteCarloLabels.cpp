#include "QtRocket/gui/dialogs/simulation/MonteCarloLabels.h"

#include <QString>

#include "QtRocket/gui/plot/MonteCarloMetricPlot.h"
#include "QtRocket/simulation/montecarlo/MonteCarloDistribution.h"
#include "QtRocket/simulation/montecarlo/MonteCarloMetric.h"
#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

QString MonteCarloLabels::metric(MonteCarloMetric metric)
{
    return MonteCarloMetricPlot::metricLabel(metric);
}

QString MonteCarloLabels::parameter(MonteCarloParameter parameter)
{
    switch (parameter)
    {
        case MonteCarloParameter::WIND_SPEED:
            //: LandingDispersionDlg.parameter.windSpeed
            return tr("Wind speed");
        case MonteCarloParameter::WIND_DIRECTION:
            //: LandingDispersionDlg.parameter.windDirection
            return tr("Wind direction");
        case MonteCarloParameter::AIR_DENSITY:
            //: LandingDispersionDlg.parameter.airDensity
            return tr("Air density");
        case MonteCarloParameter::LAUNCH_GUIDE_ANGLE:
            //: LandingDispersionDlg.parameter.guideAngle
            return tr("Guide tilt");
        case MonteCarloParameter::LAUNCH_GUIDE_DIRECTION:
            //: LandingDispersionDlg.parameter.guideDirection
            return tr("Guide azimuth");
        case MonteCarloParameter::TOTAL_MASS:
            //: LandingDispersionDlg.parameter.mass
            return tr("Total mass");
        case MonteCarloParameter::CG_AXIAL:
            //: LandingDispersionDlg.parameter.axialCg
            return tr("Axial CG");
        case MonteCarloParameter::AXIAL_DRAG:
            //: LandingDispersionDlg.parameter.axialDrag
            return tr("Axial drag");
        case MonteCarloParameter::NORMAL_FORCE:
            //: LandingDispersionDlg.parameter.normalForce
            return tr("Normal force and moments");
        case MonteCarloParameter::THRUST:
            //: LandingDispersionDlg.parameter.thrust
            return tr("Motor thrust");
        case MonteCarloParameter::IGNITION_DELAY:
            //: LandingDispersionDlg.parameter.ignitionDelay
            return tr("Ignition timing");
        case MonteCarloParameter::RECOVERY_DRAG:
            //: LandingDispersionDlg.parameter.recoveryDrag
            return tr("Recovery drag area");
        case MonteCarloParameter::DEPLOYMENT_DELAY:
            //: LandingDispersionDlg.parameter.deploymentDelay
            return tr("Deployment timing");
    }
    QTROCKET_UNREACHABLE();
}

QString MonteCarloLabels::distribution(MonteCarloDistribution distribution)
{
    switch (distribution)
    {
        case MonteCarloDistribution::NORMAL:
            //: LandingDispersionDlg.distribution.normal
            return tr("Normal (1\u03c3)");
        case MonteCarloDistribution::UNIFORM:
            //: LandingDispersionDlg.distribution.uniform
            return tr("Uniform (\u00b1)");
        case MonteCarloDistribution::LOG_NORMAL:
            //: LandingDispersionDlg.distribution.lognormal
            return tr("Log-normal (1\u03c3 of log)");
    }
    QTROCKET_UNREACHABLE();
}

}  // namespace QtRocket::Gui

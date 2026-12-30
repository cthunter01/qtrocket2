#include "QtRocket/gui/dialogs/print/PrintedReportTexts.h"

#include <cstddef>
#include <string>
#include <utility>

#include "QtRocket/gui/dialogs/simulation/LandingDispersionResultsDialog.h"
#include "QtRocket/gui/dialogs/simulation/MonteCarloLabels.h"
#include "QtRocket/gui/dialogs/simulation/MonteCarloMetricTableModel.h"
#include "QtRocket/gui/plot/LandingDispersionPlot.h"
#include "QtRocket/gui/plot/MonteCarloMetricPlot.h"
#include "QtRocket/gui/util/EnumText.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/plot/LandingDispersionPlotModel.h"
#include "QtRocket/plot/MonteCarloMetricPlotModel.h"
#include "QtRocket/print/DesignReportTexts.h"
#include "QtRocket/print/MonteCarloReportChartTexts.h"
#include "QtRocket/print/MonteCarloReportTexts.h"
#include "QtRocket/print/PartsDetailTexts.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/TransitionShape.h"
#include "QtRocket/simulation/montecarlo/MonteCarloDistribution.h"
#include "QtRocket/simulation/montecarlo/MonteCarloMetric.h"
#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"

namespace QtRocket::Gui
{

namespace
{

/// The header text of the column @p column of the results dialog's metric table.
[[nodiscard]] std::string metricColumn(int column)
{
    return QtStrings::toUtf8(MonteCarloMetricTableModel::columnName(column));
}

}  // namespace

DesignReportTexts PrintedReportTexts::designReport()
{
    DesignReportTexts texts;
    //: DesignReport.ROCKET_DESIGN (a constant)
    texts.rocketDesign = QtStrings::toUtf8(tr("Rocket Design"));

    //: DesignReport.STAGES (a constant); the blank at the end separates the value
    texts.stages = QtStrings::toUtf8(tr("Stages: "));
    //: DesignReport.MASS_WITH_MOTORS (a constant); the blank at the end separates the value
    texts.massWithMotors = QtStrings::toUtf8(tr("Mass (with motors): "));
    //: DesignReport.MASS_WITH_MOTOR (a constant); the blank at the end separates the value
    texts.massWithMotor = QtStrings::toUtf8(tr("Mass (with motor): "));
    //: DesignReport.MASS_EMPTY (a constant); the blank at the end separates the value
    texts.massEmpty = QtStrings::toUtf8(tr("Mass (Empty): "));
    //: DesignReport.STABILITY (a constant); the blank at the end separates the value
    texts.stability = QtStrings::toUtf8(tr("Stability: "));
    //: DesignReport.CG (a constant); the blank at the end separates the value
    texts.cg = QtStrings::toUtf8(tr("CG: "));
    //: DesignReport.CP (a constant); the blank at the end separates the value
    texts.cp = QtStrings::toUtf8(tr("CP: "));

    //: DesignReport.MOTOR (a constant)
    texts.motor = QtStrings::toUtf8(tr("Motor"));
    //: DesignReport.AVG_THRUST (a constant)
    texts.averageThrust = QtStrings::toUtf8(tr("Avg Thrust"));
    //: DesignReport.BURN_TIME (a constant)
    texts.burnTime = QtStrings::toUtf8(tr("Burn Time"));
    //: DesignReport.MAX_THRUST (a constant)
    texts.maxThrust = QtStrings::toUtf8(tr("Max Thrust"));
    //: DesignReport.TOTAL_IMPULSE (a constant)
    texts.totalImpulse = QtStrings::toUtf8(tr("Total Impulse"));
    //: DesignReport.THRUST_TO_WT (a constant)
    texts.thrustToWeight = QtStrings::toUtf8(tr("Thrust to Wt"));
    //: DesignReport.MOTOR_WT (a constant)
    texts.motorWeight = QtStrings::toUtf8(tr("Motor Wt"));
    //: DesignReport.SIZE (a constant)
    texts.size = QtStrings::toUtf8(tr("Size"));

    //: DesignReport.ALTITUDE (a constant)
    texts.altitude = QtStrings::toUtf8(tr("Altitude"));
    //: DesignReport.FLIGHT_TIME (a constant)
    texts.flightTime = QtStrings::toUtf8(tr("Flight Time"));
    //: DesignReport.OPTIMUM_DELAY (a constant)
    texts.optimumDelay = QtStrings::toUtf8(tr("Optimum Delay"));
    //: DesignReport.TIME_TO_APOGEE (a constant)
    texts.timeToApogee = QtStrings::toUtf8(tr("Time to Apogee"));
    //: DesignReport.VELOCITY_OFF_PAD (a constant)
    texts.velocityOffPad = QtStrings::toUtf8(tr("Velocity off Pad"));
    //: DesignReport.MAX_VELOCITY (a constant)
    texts.maxVelocity = QtStrings::toUtf8(tr("Max Velocity"));
    //: DesignReport.DEPLOYMENT_VELOCITY (a constant)
    texts.deploymentVelocity = QtStrings::toUtf8(tr("Velocity at Deployment"));
    //: DesignReport.LANDING_VELOCITY (a constant)
    texts.landingVelocity = QtStrings::toUtf8(tr("Landing Velocity"));

    //: DesignReport.addMotorData() (a constant without a name): the sums of the motor table
    texts.total = QtStrings::toUtf8(tr("Total:"));
    return texts;
}

PartsDetailTexts PrintedReportTexts::partsDetail()
{
    PartsDetailTexts texts;
    //: PartsDetailVisitorStrategy.LINES (a constant); the blank at the end separates the value
    texts.lines = QtStrings::toUtf8(tr("Lines: "));
    //: PartsDetailVisitorStrategy.MASS (a constant); the blank at the end separates the value
    texts.mass = QtStrings::toUtf8(tr("Mass: "));
    //: PartsDetailVisitorStrategy.LEN (a constant); the blank at the end separates the value
    texts.len = QtStrings::toUtf8(tr("Len: "));
    //: PartsDetailVisitorStrategy.THICK (a constant); the blank at the end separates the value
    texts.thick = QtStrings::toUtf8(tr("Thick: "));
    //: PartsDetailVisitorStrategy.INNER (a constant): the small "in" after "Dia" of an inner
    //: diameter, with a blank at the end
    texts.inner = QtStrings::toUtf8(tr("in "));
    //: PartsDetailVisitorStrategy.DIAMETER (a constant)
    texts.diameter = QtStrings::toUtf8(tr("Dia"));
    //: PartsDetailVisitorStrategy.OUTER (a constant): the small "out" after "Dia" of an outer
    //: diameter
    texts.outer = QtStrings::toUtf8(tr("out"));
    //: PartsDetailVisitorStrategy.WIDTH (a constant)
    texts.width = QtStrings::toUtf8(tr("Width"));
    //: PartsDetailVisitorStrategy.LENGTH (a constant)
    texts.length = QtStrings::toUtf8(tr("Length"));
    //: PartsDetailVisitorStrategy.SHROUD_LINES (a constant)
    texts.shroudLines = QtStrings::toUtf8(tr("Shroud Lines"));
    //: PartsDetailVisitorStrategy.AFT_DIAMETER (a constant); the blank at the end separates the
    //: value
    texts.aftDiameter = QtStrings::toUtf8(tr("Aft Dia: "));
    //: PartsDetailVisitorStrategy.FORE_DIAMETER (a constant); the blank at the end separates the
    //: value
    texts.foreDiameter = QtStrings::toUtf8(tr("Fore Dia: "));
    //: PartsDetailVisitorStrategy.PARTS_DETAIL (a constant)
    texts.partsDetail = QtStrings::toUtf8(tr("Parts Detail"));

    texts.componentTypeName = [](const RocketComponent& component) {
        return QtStrings::toUtf8(enumText(component.kind()));
    };
    texts.shapeName = [](TransitionShape shape) { return QtStrings::toUtf8(enumText(shape)); };
    return texts;
}

MonteCarloReportTexts PrintedReportTexts::monteCarloReport()
{
    MonteCarloReportTexts texts;
    //: monteCarloReport.title
    texts.title = QtStrings::toUtf8(tr("Monte Carlo analysis report"));
    //: monteCarloReport.noResults
    texts.noResults =
        QtStrings::toUtf8(tr("No Monte Carlo results were available for this report."));
    //: monteCarloReport.omitted.title
    texts.omittedTitle = QtStrings::toUtf8(tr("Omitted simulations"));
    //: monteCarloReport.omitted.text
    texts.omittedText = QtStrings::toUtf8(tr("No valid cached results were available for: %1."));

    //: monteCarloReport.configuration
    texts.configuration = QtStrings::toUtf8(tr("Flight configuration"));
    //: monteCarloReport.seed
    texts.seed = QtStrings::toUtf8(tr("Seed"));
    //: monteCarloReport.runs
    texts.runs = QtStrings::toUtf8(tr("Dispersed runs"));
    //: monteCarloReport.runtime
    texts.runtime = QtStrings::toUtf8(tr("Analysis runtime"));

    //: monteCarloReport.uncertainties
    texts.uncertainties = QtStrings::toUtf8(tr("Input uncertainties"));
    //: monteCarloReport.parameter
    texts.parameter = QtStrings::toUtf8(tr("Parameter"));
    //: monteCarloReport.distribution
    texts.distribution = QtStrings::toUtf8(tr("Distribution"));
    //: monteCarloReport.spread
    texts.spread = QtStrings::toUtf8(tr("Spread"));
    //: monteCarloReport.noUncertainties
    texts.noUncertainties =
        QtStrings::toUtf8(tr("All parameters were fixed at their nominal values."));

    //: monteCarloReport.outcomes
    texts.outcomes = QtStrings::toUtf8(tr("Trajectory outcomes"));
    //: monteCarloReport.trajectory
    texts.trajectory = QtStrings::toUtf8(tr("Flight branch or landing body"));
    //: monteCarloReport.valid
    texts.valid = QtStrings::toUtf8(tr("Valid"));
    //: monteCarloReport.failed
    texts.failed = QtStrings::toUtf8(tr("Failed or missing"));
    //: monteCarloReport.total
    texts.total = QtStrings::toUtf8(tr("Total"));
    //: monteCarloReport.outcome.landing
    texts.outcomeLanding = QtStrings::toUtf8(tr("%1 - landing"));
    //: monteCarloReport.outcome.metrics
    texts.outcomeMetrics = QtStrings::toUtf8(tr("%1 - flight metrics"));

    //: monteCarloReport.landing.title
    texts.landingTitle = QtStrings::toUtf8(tr("Landing dispersion - %1"));
    //: monteCarloReport.validRuns
    texts.validRuns = QtStrings::toUtf8(tr("Valid landing runs"));
    //: monteCarloReport.meanRange
    texts.meanRange = QtStrings::toUtf8(tr("Mean range from launch pad"));
    //: monteCarloReport.meanBearing
    texts.meanBearing = QtStrings::toUtf8(tr("Mean bearing"));
    //: monteCarloReport.nominalRange
    texts.nominalRange = QtStrings::toUtf8(tr("Nominal range from launch pad"));
    //: monteCarloReport.nominalBearing
    texts.nominalBearing = QtStrings::toUtf8(tr("Nominal bearing"));
    //: monteCarloReport.ellipse
    texts.ellipse = QtStrings::toUtf8(tr("%1\u03c3 ellipse (major \u00d7 minor)"));
    //: monteCarloReport.majorAxisBearing
    texts.majorAxisBearing = QtStrings::toUtf8(tr("Major-axis bearing"));

    //: monteCarloReport.metrics.title
    texts.metricsTitle = QtStrings::toUtf8(tr("Flight metrics - %1"));
    // LandingDispersionResultsDlg.metrics.col.*: the results dialog's table.
    texts.columnMetric  = metricColumn(MonteCarloMetricTableModel::kMetricColumn);
    texts.columnNominal = metricColumn(MonteCarloMetricTableModel::kNominalColumn);
    texts.columnMean    = metricColumn(MonteCarloMetricTableModel::kMeanColumn);
    texts.columnMedian  = metricColumn(MonteCarloMetricTableModel::kMedianColumn);
    texts.columnStandardDeviation =
        metricColumn(MonteCarloMetricTableModel::kStandardDeviationColumn);
    texts.columnP5    = metricColumn(MonteCarloMetricTableModel::kP5Column);
    texts.columnP95   = metricColumn(MonteCarloMetricTableModel::kP95Column);
    texts.columnValid = metricColumn(MonteCarloMetricTableModel::kValidColumn);

    // LandingDispersionResultsDlg.msg.noSuccessfulLandings: the results dialog's summary.
    texts.noSuccessfulLandings =
        QtStrings::toUtf8(LandingDispersionResultsDialog::noSuccessfulLandingsText());

    for (const MonteCarloParameter parameter : kAllMonteCarloParameters)
    {
        texts.parameterNames.at(ordinal(parameter)) =
            QtStrings::toUtf8(MonteCarloLabels::parameter(parameter));
    }
    for (const MonteCarloDistribution distribution : kAllMonteCarloDistributions)
    {
        texts.distributionNames.at(static_cast<std::size_t>(distribution)) =
            QtStrings::toUtf8(MonteCarloLabels::distribution(distribution));
    }
    for (const MonteCarloMetric metric : kAllMonteCarloMetrics)
    {
        texts.metricLabels.at(ordinal(metric)) =
            QtStrings::toUtf8(MonteCarloLabels::metric(metric));
    }

    // LandingDispersionResultsDlg.metrics.noMetric.
    texts.noMetric = MonteCarloMetricPlot::texts().noMetric;
    //: Not in OpenRocket: QtRocket's own text for the row of the outcomes table of a Monte Carlo
    //: report without a landing body and without a flight branch
    texts.noOutcome = QtStrings::toUtf8(tr("No landing body or flight branch was observed."));
    return texts;
}

MonteCarloReportChartTexts PrintedReportTexts::monteCarloReportCharts()
{
    MonteCarloReportChartTexts texts;
    // The report's own keys: a hyphen, where the results dialog's titles have a dash.
    //: monteCarloReport.landing.chartTitle
    texts.landingTitle = QtStrings::toUtf8(tr("Monte Carlo landing dispersion - %1"));
    //: monteCarloReport.metrics.chartTitle
    texts.histogramTitle = QtStrings::toUtf8(tr("Monte Carlo histogram - %1"));
    //: monteCarloReport.metrics.boxPlotTitle
    texts.boxPlotTitle = QtStrings::toUtf8(tr("Monte Carlo box plot - %1"));

    LandingDispersionPlotModel::Texts landing = LandingDispersionPlot::texts();
    texts.landingSubtitle                     = std::move(landing.subtitle);
    texts.eastAxis                            = std::move(landing.eastAxis);
    texts.northAxis                           = std::move(landing.northAxis);
    texts.seriesNames                         = std::move(landing.seriesNames);

    MonteCarloMetricPlotModel::Texts metric = MonteCarloMetricPlot::texts();
    texts.metricLabels                      = std::move(metric.metricLabels);
    texts.metricSubtitle                    = std::move(metric.subtitle);
    texts.frequency                         = std::move(metric.frequency);
    texts.nominal                           = std::move(metric.nominal);
    texts.mean                              = std::move(metric.mean);
    texts.noMetric                          = std::move(metric.noMetric);
    return texts;
}

}  // namespace QtRocket::Gui

#pragma once

#include "QtRocket/print/DesignReportTexts.h"
#include "QtRocket/print/MonteCarloReportChartTexts.h"
#include "QtRocket/print/MonteCarloReportData.h"
#include "QtRocket/print/MonteCarloReportTexts.h"
#include "QtRocket/print/PartsDetailTexts.h"

namespace QtRocket
{

class OpenRocketDocument;
class Preferences;
class ReportTextMeasurer;

/// What the reports of Print design info are made from, for TemplatePrintPlan::create(): the
/// design report (DesignReport), the parts detail (PartsDetail) and the Monte Carlo report
/// (MonteCarloReportModel, MonteCarloReportCharts). The caller owns what the references name, and
/// keeps it while create() runs; the plan it gives holds values alone.
///
/// The print dialog's choices are not here: the items and their stages are the PrintSelection,
/// the paper and its orientation the PrintSettings.
struct ReportInputs
{
    /// The design: the design report reads its rocket, its simulations and their flight data,
    /// the parts detail its rocket.
    // NOLINTNEXTLINE(cppcoreguidelines-avoid-const-or-ref-data-members): a call's arguments
    const OpenRocketDocument& document;

    /// How far the design report's figure is turned about the rocket's axis, in radians (the
    /// design view's rotation).
    double figureRotation{0.0};

    /// Whether the caller has brought the design's simulations up to date for this report ("Update
    /// simulation data"; DesignReportSimulations::updateActionOf(), of each simulation's
    /// getStatus()). The design report then leaves out a simulation that cannot run, with the data
    /// it still holds (DesignReport.java:640-643); without it that data is printed.
    bool simulationsUpdated{false};

    /// The application's preferences, of which the design report reads three: the default Mach
    /// number (of the stability's CP), the stability's second unit and how motors are named in a
    /// configuration's name.
    // NOLINTNEXTLINE(cppcoreguidelines-avoid-const-or-ref-data-members): a call's arguments
    const Preferences& preferences;

    /// The widths of the reports' texts in the font they are printed in.
    // NOLINTNEXTLINE(cppcoreguidelines-avoid-const-or-ref-data-members): a call's arguments
    const ReportTextMeasurer& measurer;

    /// The reports' labels: OpenRocket's English constants unless the caller gives its own
    /// (the GUI's tr() of each).
    DesignReportTexts designReportTexts{};
    PartsDetailTexts  partsDetailTexts{};

    /// What the Monte Carlo report is made from: the selected simulations' analyses that have a
    /// result and the names of those that have none (the print dialog prepares it from the
    /// window's cache); empty when the report is not printed.
    MonteCarloReportData monteCarloReportData{};
    /// The Monte Carlo report's texts and its charts': OpenRocket's English ones unless the caller
    /// gives its own.
    MonteCarloReportTexts      monteCarloReportTexts{};
    MonteCarloReportChartTexts monteCarloReportChartTexts{};
};

}  // namespace QtRocket

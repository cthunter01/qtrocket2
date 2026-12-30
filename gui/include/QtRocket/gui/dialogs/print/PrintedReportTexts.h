#pragma once

#include <QCoreApplication>

#include "QtRocket/print/DesignReportTexts.h"
#include "QtRocket/print/MonteCarloReportChartTexts.h"
#include "QtRocket/print/MonteCarloReportTexts.h"
#include "QtRocket/print/PartsDetailTexts.h"

namespace QtRocket::Gui
{

/// The texts of the printed reports in the GUI's language, for the core's ReportInputs: every
/// field of the four structs that hold them, each the tr() of the English text the core has as
/// its default, with its blanks and its placeholders (%1, %2, ...). In English they are the
/// defaults.
///
/// The labels of the design report and of the parts detail are constants in OpenRocket's Java
/// (DesignReport.java:145-168 and "Total:" at :500, PartsDetailVisitorStrategy.java:96-108), so
/// that OpenRocket prints them in English whatever its language; here they can be translated like
/// every other text. Those of the Monte Carlo report are texts of messages.properties
/// (monteCarloReport.*, and LandingDispersionResultsDlg.* where the report borrows the results
/// dialog's). A text that the GUI shows elsewhere under the same key is that one, translated once:
/// the parameters', distributions' and metrics' names of MonteCarloLabels, the metric table's
/// headers (MonteCarloMetricTableModel::columnName()), the text of a body without a landing
/// (LandingDispersionResultsDialog::noSuccessfulLandingsText()), and what
/// LandingDispersionPlot::texts() and MonteCarloMetricPlot::texts() have of the charts'.
///
/// The names of component types and of shapes that a report prints are translated by a function
/// each (PartsDetailTexts::componentTypeName and shapeName), through enumText(). The units, "R50",
/// "R90" and "R95" are the core's.
class PrintedReportTexts final
{
    Q_DECLARE_TR_FUNCTIONS(PrintedReportTexts)

public:
    PrintedReportTexts() = delete;

    /// The design report's labels (DesignReport's constants).
    [[nodiscard]] static DesignReportTexts designReport();

    /// The parts detail's labels (PartsDetailVisitorStrategy's constants), a component's type name
    /// (RocketComponent.getComponentName(): enumText() of its kind) and a nose cone's shape name
    /// (Transition.Shape.getName(): enumText() of it).
    [[nodiscard]] static PartsDetailTexts partsDetail();

    /// The Monte Carlo report's texts.
    [[nodiscard]] static MonteCarloReportTexts monteCarloReport();

    /// The texts of the Monte Carlo report's charts: its own three titles, and otherwise the
    /// results dialog's charts' texts.
    [[nodiscard]] static MonteCarloReportChartTexts monteCarloReportCharts();
};

}  // namespace QtRocket::Gui

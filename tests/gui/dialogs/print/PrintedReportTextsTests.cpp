// The printed reports' texts in the GUI's language (dialogs/print/PrintedReportTexts): in English
// they are the core's defaults, which the core's golden tests hold against OpenRocket's reports,
// and every one of them goes through tr(), those that the results dialog shows too through the
// dialog's own. No JUnit test covers OpenRocket's constants.

#include "QtRocket/gui/dialogs/print/PrintedReportTexts.h"

#include <cstddef>
#include <format>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QCoreApplication>
#include <QString>
#include <QTranslator>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/dialogs/simulation/MonteCarloMetricTableModel.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/print/DesignReportTexts.h"
#include "QtRocket/print/MonteCarloReportChartTexts.h"
#include "QtRocket/print/MonteCarloReportTexts.h"
#include "QtRocket/print/PartsDetailTexts.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/TransitionShape.h"
#include "dialogs/simulation/MonteCarloMetricsTestSupport.h"
#include "print/PrintPageChecks.h"
#include "util/MarkingTranslator.h"

namespace QtRocket::Gui
{

namespace
{

using PrintedReportTextsTest = Gui::Test::GuiTest;

/// The texts of a struct: the names of its members (an array's with the index) and their texts.
using NamedTexts = std::vector<std::pair<std::string, std::string>>;

/// Adds the texts of @p array, the member @p name, to @p texts.
template <class Array>
void addArray(NamedTexts& texts, std::string_view name, const Array& array)
{
    std::size_t index = 0;
    for (const std::string& text : array)
    {
        texts.emplace_back(std::format("{}[{}]", name, index), text);
        ++index;
    }
}

// The lists below name every member of their structs in a structured binding, which does not
// compile once a struct has a member more or less.

[[nodiscard]] NamedTexts textsOf(const DesignReportTexts& report)
{
    const auto& [rocketDesign, stages, massWithMotors, massWithMotor, massEmpty, stability, cg, cp,
                 motor, averageThrust, burnTime, maxThrust, totalImpulse, thrustToWeight,
                 motorWeight, size, altitude, flightTime, optimumDelay, timeToApogee,
                 velocityOffPad, maxVelocity, deploymentVelocity, landingVelocity, total] = report;
    return {{"rocketDesign", rocketDesign},
            {"stages", stages},
            {"massWithMotors", massWithMotors},
            {"massWithMotor", massWithMotor},
            {"massEmpty", massEmpty},
            {"stability", stability},
            {"cg", cg},
            {"cp", cp},
            {"motor", motor},
            {"averageThrust", averageThrust},
            {"burnTime", burnTime},
            {"maxThrust", maxThrust},
            {"totalImpulse", totalImpulse},
            {"thrustToWeight", thrustToWeight},
            {"motorWeight", motorWeight},
            {"size", size},
            {"altitude", altitude},
            {"flightTime", flightTime},
            {"optimumDelay", optimumDelay},
            {"timeToApogee", timeToApogee},
            {"velocityOffPad", velocityOffPad},
            {"maxVelocity", maxVelocity},
            {"deploymentVelocity", deploymentVelocity},
            {"landingVelocity", landingVelocity},
            {"total", total}};
}

/// Without the two functions, which have tests of their own.
[[nodiscard]] NamedTexts textsOf(const PartsDetailTexts& detail)
{
    const auto& [lines, mass, len, thick, inner, diameter, outer, width, length, shroudLines,
                 aftDiameter, foreDiameter, partsDetail, componentTypeName, shapeName] = detail;
    EXPECT_TRUE(componentTypeName);
    EXPECT_TRUE(shapeName);
    return {{"lines", lines},
            {"mass", mass},
            {"len", len},
            {"thick", thick},
            {"inner", inner},
            {"diameter", diameter},
            {"outer", outer},
            {"width", width},
            {"length", length},
            {"shroudLines", shroudLines},
            {"aftDiameter", aftDiameter},
            {"foreDiameter", foreDiameter},
            {"partsDetail", partsDetail}};
}

[[nodiscard]] NamedTexts textsOf(const MonteCarloReportTexts& report)
{
    const auto& [title, noResults, omittedTitle, omittedText, configuration, seed, runs, runtime,
                 uncertainties, parameter, distribution, spread, noUncertainties, outcomes,
                 trajectory, valid, failed, total, outcomeLanding, outcomeMetrics, landingTitle,
                 validRuns, meanRange, meanBearing, nominalRange, nominalBearing, ellipse,
                 majorAxisBearing, metricsTitle, columnMetric, columnNominal, columnMean,
                 columnMedian, columnStandardDeviation, columnP5, columnP95, columnValid,
                 noSuccessfulLandings, parameterNames, distributionNames, metricLabels, noMetric,
                 noOutcome] = report;
    NamedTexts texts{{"title", title},
                     {"noResults", noResults},
                     {"omittedTitle", omittedTitle},
                     {"omittedText", omittedText},
                     {"configuration", configuration},
                     {"seed", seed},
                     {"runs", runs},
                     {"runtime", runtime},
                     {"uncertainties", uncertainties},
                     {"parameter", parameter},
                     {"distribution", distribution},
                     {"spread", spread},
                     {"noUncertainties", noUncertainties},
                     {"outcomes", outcomes},
                     {"trajectory", trajectory},
                     {"valid", valid},
                     {"failed", failed},
                     {"total", total},
                     {"outcomeLanding", outcomeLanding},
                     {"outcomeMetrics", outcomeMetrics},
                     {"landingTitle", landingTitle},
                     {"validRuns", validRuns},
                     {"meanRange", meanRange},
                     {"meanBearing", meanBearing},
                     {"nominalRange", nominalRange},
                     {"nominalBearing", nominalBearing},
                     {"ellipse", ellipse},
                     {"majorAxisBearing", majorAxisBearing},
                     {"metricsTitle", metricsTitle},
                     {"columnMetric", columnMetric},
                     {"columnNominal", columnNominal},
                     {"columnMean", columnMean},
                     {"columnMedian", columnMedian},
                     {"columnStandardDeviation", columnStandardDeviation},
                     {"columnP5", columnP5},
                     {"columnP95", columnP95},
                     {"columnValid", columnValid},
                     {"noSuccessfulLandings", noSuccessfulLandings},
                     {"noMetric", noMetric},
                     {"noOutcome", noOutcome}};
    addArray(texts, "parameterNames", parameterNames);
    addArray(texts, "distributionNames", distributionNames);
    addArray(texts, "metricLabels", metricLabels);
    return texts;
}

[[nodiscard]] NamedTexts textsOf(const MonteCarloReportChartTexts& charts)
{
    const auto& [landingTitle, histogramTitle, boxPlotTitle, landingSubtitle, eastAxis, northAxis,
                 seriesNames, metricLabels, metricSubtitle, frequency, nominal, mean, noMetric] =
        charts;
    NamedTexts texts{{"landingTitle", landingTitle},
                     {"histogramTitle", histogramTitle},
                     {"boxPlotTitle", boxPlotTitle},
                     {"landingSubtitle", landingSubtitle},
                     {"eastAxis", eastAxis},
                     {"northAxis", northAxis},
                     {"metricSubtitle", metricSubtitle},
                     {"frequency", frequency},
                     {"nominal", nominal},
                     {"mean", mean},
                     {"noMetric", noMetric}};
    addArray(texts, "seriesNames", seriesNames);
    addArray(texts, "metricLabels", metricLabels);
    return texts;
}

/// @p texts as Gui::Test::MarkingTranslator translates them: each in brackets.
[[nodiscard]] NamedTexts marked(NamedTexts texts)
{
    for (auto& [name, text] : texts)
    {
        text = std::format("[{}]", text);
    }
    return texts;
}

/// The number of texts of the four structs: the constants of DesignReport.java:145-168 with
/// "Total:", those of PartsDetailVisitorStrategy.java:96-108, and the Monte Carlo report's and
/// its charts' with their arrays of names.
constexpr std::size_t kDesignReportTexts = 25;
constexpr std::size_t kPartsDetailTexts  = 13;
constexpr std::size_t kMonteCarloTexts   = 40 + 13 + 3 + 7;
constexpr std::size_t kChartTexts        = 11 + 7 + 7;

TEST_F(PrintedReportTextsTest, InEnglishTheyAreTheCoresTexts)
{
    // Letter for letter, the blanks at their ends and the placeholders too.
    const NamedTexts design = textsOf(PrintedReportTexts::designReport());
    EXPECT_EQ(design.size(), kDesignReportTexts);
    EXPECT_EQ(design, textsOf(DesignReportTexts()));
    const NamedTexts parts = textsOf(PrintedReportTexts::partsDetail());
    EXPECT_EQ(parts.size(), kPartsDetailTexts);
    EXPECT_EQ(parts, textsOf(PartsDetailTexts()));
    const NamedTexts monteCarlo = textsOf(PrintedReportTexts::monteCarloReport());
    EXPECT_EQ(monteCarlo.size(), kMonteCarloTexts);
    EXPECT_EQ(monteCarlo, textsOf(MonteCarloReportTexts()));
    const NamedTexts charts = textsOf(PrintedReportTexts::monteCarloReportCharts());
    EXPECT_EQ(charts.size(), kChartTexts);
    EXPECT_EQ(charts, textsOf(MonteCarloReportChartTexts()));
}

TEST_F(PrintedReportTextsTest, EveryTextIsTranslated)
{
    // A text that nobody filled would still be the core's English one, without the brackets.
    const Gui::Test::InstalledMarkingTranslator translator;
    EXPECT_EQ(textsOf(PrintedReportTexts::designReport()), marked(textsOf(DesignReportTexts())));
    EXPECT_EQ(textsOf(PrintedReportTexts::partsDetail()), marked(textsOf(PartsDetailTexts())));
    EXPECT_EQ(textsOf(PrintedReportTexts::monteCarloReport()),
              marked(textsOf(MonteCarloReportTexts())));
    EXPECT_EQ(textsOf(PrintedReportTexts::monteCarloReportCharts()),
              marked(textsOf(MonteCarloReportChartTexts())));
}

/// A translator that knows every text: "<context>: <English text>".
class ContextTranslator final : public QTranslator
{
public:
    [[nodiscard]] QString translate(const char* context, const char* sourceText,
                                    const char* /*disambiguation*/, int /*n*/) const override
    {
        return QString::fromUtf8(context) + QStringLiteral(": ") + QString::fromUtf8(sourceText);
    }

    [[nodiscard]] bool isEmpty() const override { return false; }
};

/// Installs a ContextTranslator for as long as it lives.
class InstalledContextTranslator
{
public:
    InstalledContextTranslator() { QCoreApplication::installTranslator(&m_translator); }
    ~InstalledContextTranslator() { QCoreApplication::removeTranslator(&m_translator); }
    InstalledContextTranslator(const InstalledContextTranslator&)            = delete;
    InstalledContextTranslator& operator=(const InstalledContextTranslator&) = delete;
    InstalledContextTranslator(InstalledContextTranslator&&)                 = delete;
    InstalledContextTranslator& operator=(InstalledContextTranslator&&)      = delete;

private:
    ContextTranslator m_translator;
};

/// The headers of the results dialog's metric table, column by column.
[[nodiscard]] std::vector<std::string> metricTableHeaders()
{
    const MonteCarloMetricTableModel table(Gui::Test::handMadeMetricsResult(), "Simulation 1");
    std::vector<std::string>         headers;
    for (int column = 0; column < table.columnCount(); ++column)
    {
        headers.push_back(QtStrings::toUtf8(table.headerData(column, Qt::Horizontal).toString()));
    }
    return headers;
}

/// The headers of the report's metric tables, in the order of the results dialog's.
[[nodiscard]] std::vector<std::string> metricColumnsOf(const MonteCarloReportTexts& texts)
{
    return {texts.columnMetric,
            texts.columnNominal,
            texts.columnMean,
            texts.columnMedian,
            texts.columnStandardDeviation,
            texts.columnP5,
            texts.columnP95,
            texts.columnValid};
}

TEST_F(PrintedReportTextsTest, WhatTheResultsDialogShowsTooIsTranslatedOnce)
{
    // LandingDispersionResultsDlg.metrics.col.* and msg.noSuccessfulLandings: a translation of the
    // dialog's text is the report's.
    const InstalledContextTranslator translator;
    const MonteCarloReportTexts      texts = PrintedReportTexts::monteCarloReport();
    EXPECT_EQ(metricColumnsOf(texts), metricTableHeaders());
    // The context is asked for: without it the texts would be the same whoever translates them.
    EXPECT_TRUE(texts.columnMetric.contains("MonteCarloMetricTableModel: ")) << texts.columnMetric;
    EXPECT_EQ(
        texts.noSuccessfulLandings,
        "QtRocket::Gui::LandingDispersionResultsDialog: No dispersed run produced a landing for "
        "this body.");
}

/// Success when @p texts names the type of every component of the example @p file as the component
/// does (RocketComponent::getComponentName()), between @p before and @p after.
[[nodiscard]] ::testing::AssertionResult namesTheTypesOf(const std::string&      file,
                                                         const PartsDetailTexts& texts,
                                                         std::string_view        before,
                                                         std::string_view        after)
{
    const std::unique_ptr<OpenRocketDocument> document = Gui::Test::settledExample(file);
    if (document == nullptr)
    {
        return ::testing::AssertionFailure() << "no design";
    }
    int components = 0;
    for (const RocketComponent& component : document->getRocket().subtree())
    {
        const std::string expected =
            std::format("{}{}{}", before, component.getComponentName(), after);
        if (const std::string name = texts.componentTypeName(component); name != expected)
        {
            return ::testing::AssertionFailure() << name << ", not " << expected;
        }
        ++components;
    }
    return components > 1 ? ::testing::AssertionSuccess()
                          : ::testing::AssertionFailure() << "no component";
}

TEST_F(PrintedReportTextsTest, AComponentsTypeIsItsKindsText)
{
    // RocketComponent.getComponentName(), a translated text in OpenRocket.
    const PartsDetailTexts texts = PrintedReportTexts::partsDetail();
    for (const char* const file : {"Parallel booster staging.ork",
                                   "Pods--airframes and winglets.ork", "A simple model rocket.ork"})
    {
        EXPECT_TRUE(namesTheTypesOf(file, texts, "", "")) << file;
    }
    // Translated when it is asked for.
    const Gui::Test::InstalledMarkingTranslator translator;
    EXPECT_TRUE(namesTheTypesOf("Parallel booster staging.ork", texts, "[", "]"));
}

TEST_F(PrintedReportTextsTest, AShapesNameIsItsEnumsText)
{
    // Transition.Shape.getName(), a translated text in OpenRocket.
    const PartsDetailTexts texts = PrintedReportTexts::partsDetail();
    for (const TransitionShape shape : kAllTransitionShapes)
    {
        EXPECT_EQ(texts.shapeName(shape), displayName(shape));
    }
    const Gui::Test::InstalledMarkingTranslator translator;
    EXPECT_EQ(texts.shapeName(TransitionShape::OGIVE),
              std::format("[{}]", displayName(TransitionShape::OGIVE)));
}

}  // namespace

}  // namespace QtRocket::Gui

#include "QtRocket/plot/CAPlotModel.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/componentanalysis/CADataBranch.h"
#include "QtRocket/componentanalysis/CADataType.h"
#include "QtRocket/componentanalysis/CADomainDataType.h"
#include "QtRocket/plot/CAPlotConfiguration.h"
#include "QtRocket/plot/PlotAxisBounds.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/TrapezoidFinSet.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/LineStyle.h"
#include "QtRocket/util/Uuid.h"
#include "unit/DefaultUnitsGuard.h"

namespace
{

using QtRocket::BugError;
using QtRocket::CADataBranch;
using QtRocket::CADataType;
using QtRocket::CADataTypeId;
using QtRocket::CADomainDataType;
using QtRocket::CAPlotConfiguration;
using QtRocket::CAPlotModel;
using QtRocket::Uuid;

/// The zero-width space, the symbol of the units of the groups NONE and COEFFICIENT.
constexpr std::string_view kZwsp = "\xE2\x80\x8B";

constexpr Uuid kGone{0x3333333333333333ULL, 0x3333333333333333ULL};

[[nodiscard]] const CADataType& type(CADataTypeId id)
{
    return CADataType::get(id);
}

[[nodiscard]] const CADomainDataType& mach()
{
    return CADomainDataType::get(CADataTypeId::MACH);
}

/// A design of a stage with a body tube "Airframe" holding a fin set "Fins", the rocket named
/// "Model", and a sweep over the Mach numbers 0, 0.5 and 1 with the CP of the rocket and the body
/// tube, the total CD of the rocket and the CNa of the fins.
struct Design
{
    Design()
    {
        rocket.setName("Model");
        tube.setName("Airframe");
        fins.setName("Fins");
        data.addType(mach());
        const std::vector<double> cps{0.25, 0.25, 0.3};
        for (std::size_t i = 0; i < cps.size(); ++i)
        {
            data.addPoint();
            data.setDomainValue(mach(), 0.5 * static_cast<double>(i));
            data.setValue(type(CADataTypeId::CP_X), rocket.getId(), cps[i]);
            data.setValue(type(CADataTypeId::CP_X), tube.getId(), cps[i] / 2);
            data.setValue(type(CADataTypeId::TOTAL_CD), rocket.getId(), 0.5 + cps[i]);
            data.setValue(type(CADataTypeId::CNA), fins.getId(), -2.0 - cps[i]);
        }
    }

    QtRocket::Rocket           rocket;
    QtRocket::AxialStage&      stage = rocket.addChild(std::make_unique<QtRocket::AxialStage>());
    QtRocket::BodyTube&        tube  = stage.addChild(std::make_unique<QtRocket::BodyTube>());
    QtRocket::TrapezoidFinSet& fins  = tube.addChild(std::make_unique<QtRocket::TrapezoidFinSet>());
    CADataBranch               data{"Parameter Sweep"};
};

/// A custom configuration over the Mach number: the CNa of the fins on the right axis, the CP of
/// the rocket and the body tube in mm on the left one, and the rocket's total CD on an automatic
/// axis.
[[nodiscard]] CAPlotConfiguration threeRows(const Design& design)
{
    CAPlotConfiguration configuration = CAPlotConfiguration::customConfiguration();
    configuration.addPlotDataType(type(CADataTypeId::CNA), 1);
    configuration.setPlotDataComponents(0, std::vector<Uuid>{design.fins.getId()});
    configuration.addPlotDataType(type(CADataTypeId::CP_X), 0);
    const QtRocket::Unit* millimetres =
        type(CADataTypeId::CP_X).getUnitGroup().getUnit(std::string_view("mm"));
    QTROCKET_ASSERT(millimetres != nullptr);
    configuration.setPlotDataUnit(1, *millimetres);
    configuration.setPlotDataComponents(
        1, std::vector<Uuid>{design.rocket.getId(), design.tube.getId()});
    configuration.addPlotDataType(type(CADataTypeId::TOTAL_CD));
    configuration.setPlotDataComponents(2, std::vector<Uuid>{design.rocket.getId()});
    return configuration;
}

/// A Translator that brackets the English text and records the keys it is asked for in @p keys.
[[nodiscard]] CAPlotModel::Translator bracketingTranslator(std::vector<std::string>& keys)
{
    return [&keys](std::string_view key, std::string_view englishText) {
        keys.emplace_back(key);
        return "[" + std::string(englishText) + "]";
    };
}

/// The names of @p model's series, in order.
[[nodiscard]] std::vector<std::string> seriesNames(const CAPlotModel& model)
{
    std::vector<std::string> names;
    for (const CAPlotModel::Series& series : model.getSeries())
    {
        names.push_back(series.name);
    }
    return names;
}

/// "<row>/<component> <axis> <colour index> <legend key>" of each series of @p model.
[[nodiscard]] std::vector<std::string> seriesPlaces(const CAPlotModel& model)
{
    std::vector<std::string> places;
    for (const CAPlotModel::Series& series : model.getSeries())
    {
        places.push_back(std::to_string(series.row) + "/" + std::to_string(series.component) + " " +
                         std::to_string(series.axis) + " " + std::to_string(series.colorIndex) +
                         " " + series.legendKey);
    }
    return places;
}

/// "<series> <label> <key> <colour index>" of each legend entry of @p model.
[[nodiscard]] std::vector<std::string> legendEntries(const CAPlotModel& model)
{
    std::vector<std::string> entries;
    for (const CAPlotModel::LegendEntry& entry : model.getLegend())
    {
        entries.push_back(std::to_string(entry.series) + " " + entry.label + " " + entry.key + " " +
                          std::to_string(entry.colorIndex));
    }
    return entries;
}

// A series per row and component, axis by axis (the left one first), each named after its type,
// unit and component, keyed "<row>:<component>" and coloured by its place (Plot's
// getPlotColor(cumulativeSeriesCount + seriesIndex)); the automatic row goes to the left axis.
TEST(CAPlotModel, ASeriesForEveryRowAndComponentAxisByAxis)
{
    const QtRocket::Test::DefaultUnitsGuard units;
    const Design                            design;
    const CAPlotModel model("Component Analysis Plot", design.data, threeRows(design),
                            design.rocket);

    EXPECT_EQ(model.getFilledConfiguration().getAxis(2), 0);
    EXPECT_EQ(seriesNames(model),
              (std::vector<std::string>{"CP (mm) (Model)", "CP (mm) (Airframe)", "Total CD (Model)",
                                        "CN\xCE\xB1"
                                        " (Fins)"}));
    EXPECT_EQ(seriesPlaces(model), (std::vector<std::string>{"1/0 0 0 1:0", "1/1 0 1 1:1",
                                                             "2/0 0 2 2:0", "0/0 1 3 0:0"}));
    EXPECT_EQ(legendEntries(model),
              (std::vector<std::string>{"0 CP (mm) (Model) 1:0 0", "1 CP (mm) (Airframe) 1:1 1",
                                        "2 Total CD (Model) 2:0 2",
                                        "3 CN\xCE\xB1"
                                        " (Fins) 0:0 3"}));
    const CAPlotModel::Series& cp = model.getSeries().at(0);
    EXPECT_EQ(cp.componentId, design.rocket.getId());
    EXPECT_EQ(cp.label, "CP (mm)");
    EXPECT_EQ(cp.unit, "mm");
    EXPECT_EQ(cp.x, (std::vector<double>{0.0, 0.5, 1.0}));
    EXPECT_EQ(cp.y, (std::vector<double>{250.0, 250.0, 300.0}));
    EXPECT_EQ(model.getSeries().at(1).y, (std::vector<double>{125.0, 125.0, 150.0}));
    EXPECT_EQ(model.getSeries().at(3).unit, kZwsp);
    EXPECT_FALSE(cp.color.has_value());
    EXPECT_EQ(cp.lineStyle, QtRocket::LineStyle::SOLID);
}

// The titles, the domain (labelled without a unit for the Mach number, its range the x values'
// with 0.5 on both sides), the y axes (the rows' types joined by "; ", the filled ranges) and the
// lines at 0.
TEST(CAPlotModel, TheTitlesAxesAndMarkers)
{
    const QtRocket::Test::DefaultUnitsGuard units;
    const Design                            design;
    CAPlotConfiguration                     configuration = threeRows(design);
    configuration.setName(std::string(CAPlotConfiguration::kTotalCDName),
                          std::string(CAPlotConfiguration::kTotalCDNameKey));
    const CAPlotModel model("Component Analysis Plot", design.data, configuration, design.rocket);

    EXPECT_EQ(model.getTitle(), "Component Analysis Plot");
    EXPECT_EQ(model.getSubtitle(), "Total CD vs. Mach number");
    EXPECT_EQ(model.getDomainLabel(), "Mach number");
    EXPECT_EQ(model.getDomainRange().min, -0.5);
    EXPECT_EQ(model.getDomainRange().max, 1.5);
    EXPECT_EQ(model.getYAxes()[0].label, "CP; Total CD");
    EXPECT_EQ(model.getYAxes()[1].label, "CN\xCE\xB1");
    EXPECT_TRUE(model.getYAxes()[0].hasSeries);
    EXPECT_TRUE(model.getYAxes()[1].hasSeries);
    const QtRocket::PlotAxisBounds& left = model.getFilledConfiguration().getAllAxes()[0];
    EXPECT_EQ(model.getYAxes()[0].range.min, left.getMinValue());
    EXPECT_EQ(model.getYAxes()[0].range.max, left.getMaxValue());
    // The right axis is all negative (bug 131): its range spans its values only.
    EXPECT_LT(model.getYAxes()[1].range.max, 0.0);
    EXPECT_EQ(CAPlotModel::kDomainMarker, 0.0);
    EXPECT_EQ(CAPlotModel::kRangeMarker, 0.0);
}

// Plot.formatTooltip(): the series' name, the type's raw name (its HTML kept) with the value in
// the row's unit, the domain's name with the value in its unit, no time.
TEST(CAPlotModel, TheToolTipsNameTheRawTypeAndTheDomain)
{
    const QtRocket::Test::DefaultUnitsGuard units;
    const Design                            design;
    const CAPlotModel model("Component Analysis Plot", design.data, threeRows(design),
                            design.rocket);

    EXPECT_EQ(model.getToolTip(0, 2).toHtml(),
              "<html><b><i>CP (mm) (Model)</i></b><br>CP: 300 mm<br>Mach number: 1 " +
                  std::string(kZwsp) + "<br></html>");
    EXPECT_EQ(model.getToolTip(2, 1).toHtml(),
              "<html><b><i>Total CD (Model)</i></b><br><html>Total C<sub>D</sub>: 0.75 " +
                  std::string(kZwsp) + "<br>Mach number: 0.5 " + std::string(kZwsp) +
                  "<br></html>");
    EXPECT_FALSE(model.getToolTip(0, 0).time.has_value());
    EXPECT_THROW(static_cast<void>(model.getToolTip(4, 0)), BugError);
    EXPECT_THROW(static_cast<void>(model.getToolTip(0, 3)), BugError);
}

// OpenRocket bug 132's plot part: a chosen component without a column (gone or inactive) has no
// series, no legend entry and no colour (Java: IndexOutOfBoundsException); nor has a row without
// components chosen. A component the design no longer holds, whose column the sweep still has, is
// named by the label alone (Java's empty name of a null component).
TEST(CAPlotModel, AComponentWithoutDataIsLeftOut)
{
    const QtRocket::Test::DefaultUnitsGuard units;
    Design                                  design;
    // A column of the component that is gone: NaN, NaN and 1 (setValue() writes the last point).
    design.data.setValue(type(CADataTypeId::CNA), kGone, 1.0);
    CAPlotConfiguration configuration = CAPlotConfiguration::customConfiguration();
    configuration.addPlotDataType(type(CADataTypeId::CP_X), 0);
    configuration.setPlotDataComponents(
        0, std::vector<Uuid>{design.fins.getId(), design.tube.getId(), design.rocket.getId()});
    configuration.addPlotDataType(type(CADataTypeId::TOTAL_CD), 1);
    configuration.addPlotDataType(type(CADataTypeId::CNA), 1);
    configuration.setPlotDataComponents(2, std::vector<Uuid>{kGone});

    const CAPlotModel model("Component Analysis Plot", design.data, configuration, design.rocket);

    EXPECT_EQ(seriesPlaces(model),
              (std::vector<std::string>{"0/1 0 0 0:1", "0/2 0 1 0:2", "2/0 1 2 2:0"}));
    EXPECT_EQ(model.getSeries().at(2).name, "CN\xCE\xB1");
    EXPECT_EQ(model.getLegend().size(), 3U);
    EXPECT_EQ(model.getYAxes()[1].label, "Total CD; CN\xCE\xB1");
}

// A sweep without points, or without the domain's column, has no series (Java: no series, and a
// NullPointerException).
TEST(CAPlotModel, NoSeriesWithoutTheDomainsValues)
{
    const QtRocket::Test::DefaultUnitsGuard units;
    const Design                            design;
    CAPlotConfiguration overAoa("Custom", CADomainDataType::get(CADataTypeId::AOA));
    overAoa.addPlotDataType(type(CADataTypeId::CP_X), 0);
    overAoa.setPlotDataComponents(0, std::vector<Uuid>{design.rocket.getId()});
    const CAPlotModel otherDomain("Component Analysis Plot", design.data, overAoa, design.rocket);
    EXPECT_TRUE(otherDomain.getSeries().empty());
    EXPECT_FALSE(otherDomain.getYAxes()[0].hasSeries);
    EXPECT_TRUE(std::isnan(otherDomain.getDomainRange().min));

    CADataBranch empty("Parameter Sweep");
    empty.addType(mach());
    const CAPlotModel nothing("Component Analysis Plot", empty, threeRows(design), design.rocket);
    EXPECT_TRUE(nothing.getSeries().empty());
    EXPECT_EQ(nothing.getYAxes()[0].label, "CP; Total CD");
}

// The names OpenRocket translates go through the Translator with their keys of
// messages.properties: the types', the domain's and the configuration's; CNa has none.
TEST(CAPlotModel, TheTranslatorNamesTheTypesAndTheConfiguration)
{
    const QtRocket::Test::DefaultUnitsGuard units;
    const Design                            design;
    std::vector<std::string>                keys;
    const CAPlotModel model("Component Analysis Plot", design.data, threeRows(design),
                            design.rocket, bracketingTranslator(keys));

    EXPECT_EQ(model.getSubtitle(), "[Custom]");
    EXPECT_EQ(model.getDomainLabel(), "[Mach number]");
    EXPECT_EQ(model.getSeries().at(0).name, "[CP] (mm) (Model)");
    EXPECT_EQ(model.getSeries().at(3).name,
              "CN\xCE\xB1"
              " (Fins)");
    EXPECT_EQ(model.getToolTip(0, 0).toHtml(),
              "<html><b><i>[CP] (mm) (Model)</i></b><br>[CP]: 250 "
              "mm<br>[Mach number]: 0 " +
                  std::string(kZwsp) + "<br></html>");
    EXPECT_NE(std::ranges::find(keys, "simplotpanel.CUSTOM"), keys.end());
    EXPECT_NE(std::ranges::find(keys, "CADomainDataType.lbl.machnumber"), keys.end());
    EXPECT_EQ(std::ranges::find(keys, ""), keys.end());
}

// A row's own colour and line style are the series' (the plot panel of the component analysis
// sets none, but the configuration can hold them).
TEST(CAPlotModel, ARowsColourAndLineStyleAreItsSeries)
{
    const QtRocket::Test::DefaultUnitsGuard units;
    const Design                            design;
    CAPlotConfiguration                     configuration = threeRows(design);
    configuration.setPlotDataColor(1, QtRocket::Color{10, 20, 30});
    configuration.setPlotDataLineStyle(1, QtRocket::LineStyle::DASHED);
    const CAPlotModel model("Component Analysis Plot", design.data, configuration, design.rocket);

    EXPECT_EQ(model.getSeries().at(1).color, std::optional(QtRocket::Color{10, 20, 30}));
    EXPECT_EQ(model.getSeries().at(1).lineStyle, QtRocket::LineStyle::DASHED);
    EXPECT_EQ(model.getSeries().at(1).colorIndex, 1);
    EXPECT_EQ(model.getLegend().at(1).color, std::optional(QtRocket::Color{10, 20, 30}));
    EXPECT_FALSE(model.getSeries().at(2).color.has_value());
}

/// SimulationChartTest's analysis: the total CD of @p first and @p second at Mach 0.1 and 0.2
/// (its addAnalysisPoint()).
[[nodiscard]] CADataBranch twoComponentsSweep(const Uuid& first, const Uuid& second)
{
    CADataBranch branch("Analysis", {mach(), type(CADataTypeId::TOTAL_CD)});
    for (const std::array<double, 3>& point :
         {std::array{0.1, 0.2, 0.3}, std::array{0.2, 0.25, 0.35}})
    {
        branch.addPoint();
        branch.setDomainValue(mach(), point[0]);
        branch.setValue(type(CADataTypeId::TOTAL_CD), first, point[1]);
        branch.setValue(type(CADataTypeId::TOTAL_CD), second, point[2]);
    }
    return branch;
}

// Two components of the same name have a legend entry each, told apart by their keys (the model's
// part of SimulationChartTest.componentAnalysisLegendHighlightsOnlyMatchingSeries, whose legend
// highlight is the GUI plot's).
TEST(CAPlotModel, TwoComponentsNamedAlikeHaveALegendEntryEach)
{
    const QtRocket::Test::DefaultUnitsGuard units;
    QtRocket::Rocket                        rocket;
    QtRocket::AxialStage& stage  = rocket.addChild(std::make_unique<QtRocket::AxialStage>());
    QtRocket::BodyTube&   first  = stage.addChild(std::make_unique<QtRocket::BodyTube>());
    QtRocket::BodyTube&   second = stage.addChild(std::make_unique<QtRocket::BodyTube>());
    first.setName("Body Tube");
    second.setName("Body Tube");
    const CADataBranch  branch = twoComponentsSweep(first.getId(), second.getId());
    CAPlotConfiguration configuration("Test", mach());
    configuration.addPlotDataType(type(CADataTypeId::TOTAL_CD), 0);
    configuration.setPlotDataComponents(0, std::vector<Uuid>{first.getId(), second.getId()});

    const CAPlotModel model("Test", branch, configuration, rocket);

    ASSERT_EQ(model.getLegend().size(), 2U);
    EXPECT_EQ(model.getLegend()[0].label, "Total CD (Body Tube)");
    EXPECT_EQ(model.getLegend()[0].label, model.getLegend()[1].label);
    EXPECT_EQ(model.getLegend()[0].key, "0:0");
    EXPECT_EQ(model.getLegend()[1].key, "0:1");
    EXPECT_EQ(model.getSeries()[1].y, (std::vector<double>{0.3, 0.35}));
}

}  // namespace

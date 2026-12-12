#include "plot/CAPlotTestSupport.h"

#include <array>
#include <cstddef>
#include <memory>
#include <string_view>
#include <vector>

#include "QtRocket/componentanalysis/CADataBranch.h"
#include "QtRocket/componentanalysis/CADataType.h"
#include "QtRocket/componentanalysis/CADomainDataType.h"
#include "QtRocket/gui/plot/CAPlot.h"
#include "QtRocket/plot/CAPlotConfiguration.h"
#include "QtRocket/plot/CAPlotModel.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/TrapezoidFinSet.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket::Gui::Test
{

namespace
{

[[nodiscard]] const CADataType& sweptType(CADataTypeId id)
{
    return CADataType::get(id);
}

[[nodiscard]] const CADomainDataType& sweptMach()
{
    return CADomainDataType::get(CADataTypeId::MACH);
}

}  // namespace

CASweptDesign::CASweptDesign()
  : stage(rocket.addChild(std::make_unique<AxialStage>())),
    tube(stage.addChild(std::make_unique<BodyTube>())),
    fins(tube.addChild(std::make_unique<TrapezoidFinSet>())),
    data("Parameter Sweep")
{
    rocket.setName("Model");
    tube.setName("Airframe");
    fins.setName("Fins");
    data.addType(sweptMach());
    const std::array<double, 3> cps{0.25, 0.25, 0.3};
    for (std::size_t i = 0; i < cps.size(); ++i)
    {
        data.addPoint();
        data.setDomainValue(sweptMach(), 0.5 * static_cast<double>(i));
        data.setValue(sweptType(CADataTypeId::CP_X), rocket.getId(), cps.at(i));
        data.setValue(sweptType(CADataTypeId::CP_X), tube.getId(), cps.at(i) / 2);
        data.setValue(sweptType(CADataTypeId::TOTAL_CD), rocket.getId(), 0.5 + cps.at(i));
        data.setValue(sweptType(CADataTypeId::CNA), fins.getId(), -2.0 - cps.at(i));
    }
}

CAPlotConfiguration caThreeRows(const CASweptDesign& design)
{
    CAPlotConfiguration configuration = CAPlotConfiguration::customConfiguration();
    configuration.addPlotDataType(sweptType(CADataTypeId::CNA), 1);
    configuration.setPlotDataComponents(0, std::vector<Uuid>{design.fins.getId()});
    configuration.addPlotDataType(sweptType(CADataTypeId::CP_X), 0);
    const Unit* const millimetres =
        sweptType(CADataTypeId::CP_X).getUnitGroup().getUnit(std::string_view("mm"));
    QTROCKET_ASSERT(millimetres != nullptr);
    configuration.setPlotDataUnit(1, *millimetres);
    configuration.setPlotDataComponents(
        1, std::vector<Uuid>{design.rocket.getId(), design.tube.getId()});
    configuration.addPlotDataType(sweptType(CADataTypeId::TOTAL_CD));
    configuration.setPlotDataComponents(2, std::vector<Uuid>{design.rocket.getId()});
    return configuration;
}

CAPlotModel caThreeRowsModel(const CASweptDesign& design)
{
    return {"Component Analysis Plot", design.data, caThreeRows(design), design.rocket,
            CAPlot::translator()};
}

}  // namespace QtRocket::Gui::Test

#pragma once

// What the tests of the component analysis plot (plot/CAPlotTests.cpp) and of its dialog
// (dialogs/componentanalysis/CAPlotDialogTests.cpp) share: a small design with a hand-made sweep
// over the Mach number (the core's CAPlotModelTests' design) and a configuration of three rows
// over it, both axes, several components and units.

#include "QtRocket/componentanalysis/CADataBranch.h"
#include "QtRocket/plot/CAPlotConfiguration.h"
#include "QtRocket/plot/CAPlotModel.h"
#include "QtRocket/rocket/Rocket.h"

namespace QtRocket
{
class AxialStage;
class BodyTube;
class TrapezoidFinSet;
}  // namespace QtRocket

namespace QtRocket::Gui::Test
{

/// A design of a stage with a body tube "Airframe" holding a fin set "Fins", the rocket named
/// "Model", and a sweep (data) over the Mach numbers 0, 0.5 and 1 with the CP of the rocket
/// (0.25, 0.25, 0.3 m) and of the body tube (half those), the total CD of the rocket (0.5 more)
/// and the CNa of the fins (-2 less them).
struct CASweptDesign
{
    CASweptDesign();

    Rocket           rocket;
    AxialStage&      stage;
    BodyTube&        tube;
    TrapezoidFinSet& fins;
    CADataBranch     data;
};

/// A custom configuration ("Custom") over the Mach number: the CNa of the fins on the right axis,
/// the CP of the rocket and of the body tube in mm on the left one, and the rocket's total CD on an
/// automatic axis (which goes to the left one).
[[nodiscard]] CAPlotConfiguration caThreeRows(const CASweptDesign& design);

/// The model of caThreeRows() over @p design's sweep, titled "Component Analysis Plot", its texts
/// translated as the GUI's (CAPlot::translator()).
[[nodiscard]] CAPlotModel caThreeRowsModel(const CASweptDesign& design);

}  // namespace QtRocket::Gui::Test

#include "QtRocket/gui/dialogs/extension/StopSimulationConfigurator.h"

#include <functional>
#include <memory>

#include <QString>

#include "QtRocket/gui/binding/BindingContext.h"
#include "QtRocket/gui/binding/IntBinding.h"
#include "QtRocket/gui/binding/ObjectSelection.h"
#include "QtRocket/gui/binding/PropertySource.h"
#include "QtRocket/gui/dialogs/extension/SimulationExtensionConfiguratorDialog.h"
#include "QtRocket/gui/widgets/BindingScope.h"
#include "QtRocket/simulation/extension/SimulationExtension.h"
#include "QtRocket/simulation/extension/example/StopSimulation.h"

namespace QtRocket::Gui
{

namespace
{

/// A source of the count property of @p get and @p set (Java: IntegerModel(extension, "<Name>",
/// min, max), its reflection's get<Name>() and set<Name>()).
[[nodiscard]] IntSource stopSimulationSource(int (StopSimulation::*get)() const,
                                             void (StopSimulation::*set)(int))
{
    return IntSource::ofObject<StopSimulation>({
        .get = [get](const StopSimulation& stop) { return std::invoke(get, stop); },
        .set = [set](StopSimulation& stop, const int& value) { std::invoke(set, stop, value); },
    });
}

/// Adds the count row @p row (Java: addRow(prompt, fieldName, min, max)) of the count of @p source,
/// from 0 to @p max, to @p dialog over @p selection.
void addCountRow(SimulationExtensionConfiguratorDialog& dialog,
                 const std::shared_ptr<BindingContext>& selection, int row, const QString& label,
                 const QString& property, const IntSource& source, int max)
{
    // OpenRocket bug 170: the IntSlider stands at its bound for a count beyond it, where Java's
    // BasicSlider(IntegerModel.getSliderModel()) throws and the configurator cannot be opened.
    dialog.addCountRow(row, label, dialog.bindings().make<IntBinding>(selection, source, 0, max),
                       property);
}

}  // namespace

bool StopSimulationConfigurator::supports(const SimulationExtension& extension) const
{
    return dynamic_cast<const StopSimulation*>(&extension) != nullptr;
}

void StopSimulationConfigurator::buildConfigurationComponent(
    SimulationExtension&                   extension, const Simulation& /*simulation*/,
    SimulationExtensionConfiguratorDialog& dialog) const
{
    auto&      stop = extensionAs<StopSimulation>(extension);
    const auto selection =
        dialog.bindings().keepContext(ObjectSelection::make<StopSimulation>(stop));

    // Java: addRow("Report Rate", "ReportRate", 0, 1000).
    addCountRow(
        dialog, selection, 0,
        //: Hard-coded English in OpenRocket (StopSimulationConfigurator): "Report Rate" + ":"
        tr("Report Rate:"), QStringLiteral("ReportRate"),
        stopSimulationSource(&StopSimulation::getReportRate, &StopSimulation::setReportRate),
        kReportRateMax);
    // Java: addRow("Stop Step", "StopStep", 0, 50000).
    addCountRow(dialog, selection, 1,
                //: Hard-coded English in OpenRocket (StopSimulationConfigurator)
                tr("Stop Step:"), QStringLiteral("StopStep"),
                stopSimulationSource(&StopSimulation::getStopStep, &StopSimulation::setStopStep),
                kStopStepMax);
    // Java: addRow("Stop Time", "StopTime", 0, 1000).
    addCountRow(dialog, selection, 2,
                //: Hard-coded English in OpenRocket (StopSimulationConfigurator)
                tr("Stop Time:"), QStringLiteral("StopTime"),
                stopSimulationSource(&StopSimulation::getStopTime, &StopSimulation::setStopTime),
                kStopTimeMax);
}

}  // namespace QtRocket::Gui

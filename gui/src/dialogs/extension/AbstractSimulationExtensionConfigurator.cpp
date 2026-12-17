#include "QtRocket/gui/dialogs/extension/AbstractSimulationExtensionConfigurator.h"

#include <memory>

#include <QString>
#include <QWidget>

#include "QtRocket/gui/dialogs/ModalDialog.h"
#include "QtRocket/gui/dialogs/extension/SimulationExtensionConfiguratorDialog.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/extension/SimulationExtension.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Config.h"

namespace QtRocket::Gui
{

bool AbstractSimulationExtensionConfigurator::configure(
    const std::shared_ptr<SimulationExtension>& extension, const Simulation& simulation,
    QWidget* parent) const
{
    checkSupported(extension);
    const Config before = extension->getConfig();
    {
        // Java: new JDialog(parent, getTitle(extension, simulation), APPLICATION_MODAL), the panel
        // of getConfigurationComponent(), then setVisible(true), which returns when it closes.
        ModalDialog<SimulationExtensionConfiguratorDialog> dialog(
            parent, getTitle(*extension, simulation), extension);
        buildConfigurationComponent(*extension, simulation, *dialog.get());
        static_cast<void>(dialog.exec());
    }
    // OpenRocket bug 136: Java's dialog tells nobody of the edits; the caller tells the simulation.
    return !extension->getConfig().sameEntries(before);
}

std::unique_ptr<SimulationExtensionConfiguratorDialog>
AbstractSimulationExtensionConfigurator::makeDialog(
    const std::shared_ptr<SimulationExtension>& extension, const Simulation& simulation) const
{
    checkSupported(extension);
    auto dialog = std::make_unique<SimulationExtensionConfiguratorDialog>(
        getTitle(*extension, simulation), extension, nullptr);
    buildConfigurationComponent(*extension, simulation, *dialog);
    return dialog;
}

QString AbstractSimulationExtensionConfigurator::getTitle(const SimulationExtension& extension,
                                                          const Simulation& /*simulation*/) const
{
    return QtStrings::fromUtf8(extension.getName());
}

void AbstractSimulationExtensionConfigurator::checkSupported(
    const std::shared_ptr<SimulationExtension>& extension) const
{
    if (extension == nullptr)
    {
        bug("A configurator needs the extension it configures");
    }
    if (!supports(*extension))
    {
        bug("A configurator was given an extension it does not configure: " + extension->getId());
    }
}

}  // namespace QtRocket::Gui

#include "dialogs/extension/ExtensionConfiguratorTestSupport.h"

#include <memory>
#include <string>
#include <vector>

#include <QString>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/gui/configdialog/ConfigFields.h"
#include "QtRocket/gui/dialogs/extension/SimulationExtensionConfiguratorDialog.h"
#include "QtRocket/gui/widgets/IntSlider.h"
#include "QtRocket/gui/widgets/IntSpinBox.h"
#include "QtRocket/gui/widgets/UnitSelector.h"
#include "QtRocket/gui/widgets/UnitSpinBox.h"
#include "QtRocket/gui/widgets/ValueSlider.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/util/Config.h"
#include "dialogs/simulation/SimulationDialogWalk.h"

namespace QtRocket::Gui::Test
{

ConfiguratorSimulation::ConfiguratorSimulation()
  : m_document(OpenRocketDocumentFactory::createNewRocket()),
    m_simulation(std::make_shared<Simulation>(m_document->getRocket()))
{
}

ConfiguratorSimulation::~ConfiguratorSimulation() = default;

std::vector<std::string> configurationWalk(const SimulationExtensionConfiguratorDialog& dialog)
{
    return dialogWalk(dialog.configurationPanel());
}

ConfigFields::NumberWidgets numberRowOf(const SimulationExtensionConfiguratorDialog& dialog,
                                        const QString&                               property)
{
    const QWidget&              panel = dialog.configurationPanel();
    ConfigFields::NumberWidgets row;
    row.spinBox      = panel.findChild<UnitSpinBox*>(property);
    row.unitSelector = panel.findChild<UnitSelector*>(property);
    row.slider       = panel.findChild<ValueSlider*>(property);
    if (row.spinBox == nullptr || row.unitSelector == nullptr || row.slider == nullptr)
    {
        ADD_FAILURE() << "no number row " << property.toStdString();
        return {};
    }
    return row;
}

SimulationExtensionConfiguratorDialog::CountWidgets countRowOf(
    const SimulationExtensionConfiguratorDialog& dialog, const QString& property)
{
    const QWidget&                                      panel = dialog.configurationPanel();
    SimulationExtensionConfiguratorDialog::CountWidgets row;
    row.spinBox = panel.findChild<IntSpinBox*>(property);
    row.slider  = panel.findChild<IntSlider*>(property);
    if (row.spinBox == nullptr || row.slider == nullptr)
    {
        ADD_FAILURE() << "no count row " << property.toStdString();
        return {};
    }
    return row;
}

testing::AssertionResult sameConfiguration(const Config& actual, const Config& expected)
{
    if (actual.keySet() != expected.keySet())
    {
        std::string keys;
        for (const std::string& key : actual.keySet())
        {
            keys += ' ' + key;
        }
        return testing::AssertionFailure() << "the keys are" << keys;
    }
    if (!actual.sameEntries(expected))
    {
        return testing::AssertionFailure() << "a value differs (or its type)";
    }
    return testing::AssertionSuccess();
}

}  // namespace QtRocket::Gui::Test

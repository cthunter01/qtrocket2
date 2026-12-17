#pragma once

// What the tests of the simulation extensions' configurators share (tests/gui/dialogs/extension/):
// a simulation to configure an extension of, a configurator's dialog walked as the probe
// tools/openrocket-probes/extension-configurators walks OpenRocket's panel, its rows by property,
// and a configuration compared with the one the probe printed.

#include <memory>
#include <string>
#include <vector>

#include <QString>

#include <gtest/gtest.h>

#include "QtRocket/gui/configdialog/ConfigFields.h"
#include "QtRocket/gui/dialogs/extension/SimulationExtensionConfiguratorDialog.h"

namespace QtRocket
{
class Config;
class OpenRocketDocument;
class Simulation;
}  // namespace QtRocket

namespace QtRocket::Gui::Test
{

/// A simulation of a new design, whose extensions a configurator configures (OpenRocket's three
/// configurators read nothing of it; the probe takes a new design's too).
class ConfiguratorSimulation
{
public:
    ConfiguratorSimulation();
    ~ConfiguratorSimulation();
    ConfiguratorSimulation(const ConfiguratorSimulation&)            = delete;
    ConfiguratorSimulation& operator=(const ConfiguratorSimulation&) = delete;
    ConfiguratorSimulation(ConfiguratorSimulation&&)                 = delete;
    ConfiguratorSimulation& operator=(ConfiguratorSimulation&&)      = delete;

    [[nodiscard]] const Simulation& simulation() const noexcept { return *m_simulation; }

private:
    std::unique_ptr<OpenRocketDocument> m_document;
    std::shared_ptr<Simulation>         m_simulation;
};

/// The configuration panel of @p dialog as the probe walks OpenRocket's (dialogWalk(), the probe's
/// "== panel" lines in dialogWalk()'s form: "LABEL <text>", "SPINNER <text>", a unit selector as
/// "LABEL <unit>", "SLIDER <min>..<max> at <position>", the text field as "FIELD <text>").
[[nodiscard]] std::vector<std::string> configurationWalk(
    const SimulationExtensionConfiguratorDialog& dialog);

/// The widgets of @p dialog's number row named @p property; a test failure, and null widgets,
/// when one of them is missing.
[[nodiscard]] ConfigFields::NumberWidgets numberRowOf(
    const SimulationExtensionConfiguratorDialog& dialog, const QString& property);

/// The widgets of @p dialog's count row named @p property; a test failure, and null widgets, when
/// one of them is missing (its label is not looked for: null).
[[nodiscard]] SimulationExtensionConfiguratorDialog::CountWidgets countRowOf(
    const SimulationExtensionConfiguratorDialog& dialog, const QString& property);

/// Whether @p actual holds the keys of @p expected in the same order (Java's LinkedHashMap, as
/// the probe prints a configuration) with equal values of the same type (Config::sameEntries()).
[[nodiscard]] testing::AssertionResult sameConfiguration(const Config& actual,
                                                         const Config& expected);

}  // namespace QtRocket::Gui::Test

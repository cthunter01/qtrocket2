#pragma once

#include <memory>

#include <QString>

#include "QtRocket/gui/dialogs/extension/SimulationExtensionConfigurator.h"
#include "QtRocket/util/BugError.h"

class QWidget;

namespace QtRocket
{
class Simulation;
class SimulationExtension;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class SimulationExtensionConfiguratorDialog;

/// The base of QtRocket's extension configurators (OpenRocket's
/// AbstractSwingSimulationExtensionConfigurator<E>, swing simulation/extension/): configure()
/// opens a SimulationExtensionConfiguratorDialog titled getTitle(), has the configurator fill its
/// configuration panel (buildConfigurationComponent(), Java's getConfigurationComponent()) and
/// returns when it is closed, saying whether the configuration changed (see
/// SimulationExtensionConfigurator).
///
/// A configurator holds no state (Java's keeps its open dialog in a field, and Roll Control's and
/// Stop Simulation's their panel and extension): everything a configuration needs lives in its
/// dialog, a new one each time, so that one configurator may serve any number of them.
///
/// A subclass gives supports() (Java: the extension class given to the base's constructor and
/// its isInstance()) and buildConfigurationComponent(), which casts the extension with
/// extensionAs<E>().
class AbstractSimulationExtensionConfigurator : public SimulationExtensionConfigurator
{
public:
    AbstractSimulationExtensionConfigurator()           = default;
    ~AbstractSimulationExtensionConfigurator() override = default;
    AbstractSimulationExtensionConfigurator(const AbstractSimulationExtensionConfigurator&) =
        delete;
    AbstractSimulationExtensionConfigurator& operator=(
        const AbstractSimulationExtensionConfigurator&)                                = delete;
    AbstractSimulationExtensionConfigurator(AbstractSimulationExtensionConfigurator&&) = delete;
    AbstractSimulationExtensionConfigurator& operator=(AbstractSimulationExtensionConfigurator&&) =
        delete;

    /// Opens makeDialog()'s dialog as a ModalDialog child of @p parent (or without a parent) and
    /// returns when it is closed (see SimulationExtensionConfigurator::configure()); a dialog that
    /// is destroyed while it is open (its parent closed) ends it the same way.
    /// @throws BugError when @p extension is null or not supported
    [[nodiscard]] bool configure(const std::shared_ptr<SimulationExtension>& extension,
                                 const Simulation& simulation, QWidget* parent) const final;

    /// The dialog configure() shows, made and filled but not shown: titled getTitle(), without a
    /// parent, owned by the caller (configure() makes its own; a test inspects and drives this
    /// one).
    /// @throws BugError when @p extension is null or not supported
    [[nodiscard]] std::unique_ptr<SimulationExtensionConfiguratorDialog> makeDialog(
        const std::shared_ptr<SimulationExtension>& extension, const Simulation& simulation) const;

protected:
    /// The dialog's title (Java: getTitle()): the extension's name (SimulationExtension::getName(),
    /// the core's English, as the extension list shows it).
    [[nodiscard]] virtual QString getTitle(const SimulationExtension& extension,
                                           const Simulation&          simulation) const;

    /// Fills @p dialog's configuration panel (SimulationExtensionConfiguratorDialog::
    /// configurationGrid()) with the fields of @p extension, an extension the configurator
    /// supports, of @p simulation (Java: getConfigurationComponent(extension, simulation, panel)),
    /// binding them to the extension through @p dialog's bindings().
    virtual void buildConfigurationComponent(
        SimulationExtension& extension, const Simulation& simulation,
        SimulationExtensionConfiguratorDialog& dialog) const = 0;

    /// @p extension as an E (Java: the cast (E) extension of configure()).
    /// @throws BugError when it is no E
    template <class E>
    [[nodiscard]] static E& extensionAs(SimulationExtension& extension)
    {
        auto* const typed = dynamic_cast<E*>(&extension);
        if (typed == nullptr)
        {
            bug("A configurator was given an extension of another kind");
        }
        return *typed;
    }

private:
    /// @throws BugError when @p extension is null or not supported
    void checkSupported(const std::shared_ptr<SimulationExtension>& extension) const;
};

}  // namespace QtRocket::Gui

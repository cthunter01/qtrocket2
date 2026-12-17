#include "QtRocket/gui/dialogs/simulation/SimulationExtensionMenu.h"

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QAction>
#include <QList>
#include <QMenu>
#include <QString>
#include <QWidget>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/MenuText.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/extension/SimulationExtension.h"
#include "QtRocket/simulation/extension/SimulationExtensionProvider.h"
#include "QtRocket/simulation/extension/SimulationExtensionRegistry.h"
#include "QtRocket/simulation/extension/example/AirStart.h"
#include "QtRocket/simulation/extension/example/CSVSave.h"
#include "QtRocket/simulation/extension/example/DampingMoment.h"
#include "QtRocket/simulation/extension/example/PrintSimulation.h"
#include "QtRocket/simulation/extension/example/RollControl.h"
#include "QtRocket/simulation/extension/example/StopSimulation.h"
#include "QtRocket/simulation/extension/impl/JavaCode.h"
#include "QtRocket/simulation/extension/impl/ScriptingExtension.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

namespace
{

/// The context of the menu's reports (Guard).
QString context()
{
    return QStringLiteral("Simulation extensions");
}

/// @p names (a provider's menu path) as shown texts, untranslated.
[[nodiscard]] std::vector<QString> shownTexts(const std::vector<std::string>& names)
{
    std::vector<QString> texts;
    texts.reserve(names.size());
    for (const std::string& name : names)
    {
        texts.push_back(QtStrings::fromUtf8(name));
    }
    return texts;
}

}  // namespace

SimulationExtensionMenu::SimulationExtensionMenu(std::shared_ptr<Simulation>        simulation,
                                                 const SimulationExtensionRegistry* registry,
                                                 QWidget*                           parent)
  : QMenu(parent), m_simulation(std::move(simulation))
{
    if (m_simulation == nullptr)
    {
        bug("The menu of a simulation's extensions needs the simulation");
    }
    setObjectName(QStringLiteral("extensionMenu"));
    if (registry != nullptr)
    {
        addProviderItems(*registry);
    }
    //// Copy extension
    updateCopyExtension();
}

SimulationExtensionMenu::~SimulationExtensionMenu() = default;

std::optional<std::vector<QString>> SimulationExtensionMenu::menuPathText(std::string_view id)
{
    // The providers' menu paths (OpenRocket's *Provider classes: hard-coded English, which Java
    // never translates), keyed by the extension's id.
    if (id == AirStart::kId)
    {
        return std::vector<QString>{//: Hard-coded English in OpenRocket (AirStartProvider)
                                    tr("Launch conditions"),
                                    //: Hard-coded English in OpenRocket (AirStartProvider)
                                    tr("Air-start")};
    }
    if (id == CSVSave::kId)
    {
        return std::vector<QString>{//: Hard-coded English in OpenRocket (CSVSaveProvider)
                                    tr("Reports"),
                                    //: Hard-coded English in OpenRocket (CSVSaveProvider)
                                    tr("CSV Save")};
    }
    if (id == DampingMoment::kId)
    {
        return std::vector<QString>{//: Hard-coded English in OpenRocket (DampingMomentProvider)
                                    tr("Deprecated"),
                                    //: Hard-coded English in OpenRocket (DampingMomentProvider)
                                    tr("Damping moment coefficient (Cdm) (built-in)")};
    }
    if (id == PrintSimulation::kId)
    {
        return std::vector<QString>{//: Hard-coded English in OpenRocket (PrintSimulationProvider)
                                    tr("Reports"),
                                    //: Hard-coded English in OpenRocket (PrintSimulationProvider)
                                    tr("Print Simulation")};
    }
    if (id == RollControl::kId)
    {
        return std::vector<QString>{//: Hard-coded English in OpenRocket (RollControlProvider)
                                    tr("Control Enhancements"),
                                    //: Hard-coded English in OpenRocket (RollControlProvider)
                                    tr("Roll Control")};
    }
    if (id == StopSimulation::kId)
    {
        return std::vector<QString>{//: Hard-coded English in OpenRocket (StopSimulationProvider)
                                    tr("Simulation Conditions"),
                                    //: Hard-coded English in OpenRocket (StopSimulationProvider)
                                    tr("Stop Simulation")};
    }
    return std::nullopt;
}

bool SimulationExtensionMenu::isOffered(std::string_view id) noexcept
{
    // O-M7-9: no "Scripts" submenu; QtRocket never runs these extensions.
    return id != JavaCode::kId && id != ScriptingExtension::kId;
}

void SimulationExtensionMenu::addProviderItems(const SimulationExtensionRegistry& registry)
{
    //// Use code / Launch conditions
    for (const SimulationExtensionProvider* const provider : registry.getProviders())
    {
        for (const std::string& id : provider->getIds())
        {
            if (!isOffered(id))
            {
                continue;
            }
            const std::optional<std::vector<std::string>> names = provider->getName(id);
            if (!names.has_value() || names->empty())
            {
                continue;
            }
            const std::vector<QString> path = menuPathText(id).value_or(shownTexts(*names));
            const QAction* const item = findMenu(path).addAction(MenuText::escaped(path.back()));
            connect(item, &QAction::triggered, this,
                    guarded(
                        [this, provider, id] {
                            const std::shared_ptr<SimulationExtension> extension =
                                provider->getInstance(id);
                            if (extension != nullptr)
                            {
                                Q_EMIT extensionChosen(extension);
                            }
                        },
                        context()));
        }
    }
}

QMenu& SimulationExtensionMenu::findMenu(const std::vector<QString>& path)
{
    QMenu* menu = this;
    for (std::size_t index = 0; index + 1 < path.size(); ++index)
    {
        const QString title = MenuText::escaped(path[index]);
        QMenu*        found = nullptr;
        for (const QAction* const action : menu->actions())
        {
            if (QMenu* const submenu = action->menu();
                submenu != nullptr && submenu->title() == title)
            {
                found = submenu;
                break;
            }
        }
        menu = found != nullptr ? found : menu->addMenu(title);
    }
    return *menu;
}

std::vector<std::shared_ptr<Simulation>> SimulationExtensionMenu::listedSimulations() const
{
    if (const OpenRocketDocument* const document = m_simulation->getDocument(); document != nullptr)
    {
        return document->getSimulations();
    }
    return {m_simulation};
}

void SimulationExtensionMenu::updateCopyExtension()
{
    if (m_copyMenu != nullptr)
    {
        removeAction(m_copyMenu->menuAction());
        m_copyMenu->deleteLater();
        m_copyMenu = nullptr;
    }
    for (const std::shared_ptr<Simulation>& simulation : listedSimulations())
    {
        if (simulation->getSimulationExtensions().empty())
        {
            continue;
        }
        if (m_copyMenu == nullptr)
        {
            //: simedtdlg.SimExt.copyExtension
            m_copyMenu = makeChild<QMenu>(this, tr("Copy extension"));
            m_copyMenu->setObjectName(QStringLiteral("copyExtensionMenu"));
        }
        QMenu* const menu =
            m_copyMenu->addMenu(MenuText::escaped(QtStrings::fromUtf8(simulation->getName())));
        for (const std::shared_ptr<SimulationExtension>& extension :
             simulation->getSimulationExtensions())
        {
            const QAction* const item =
                menu->addAction(MenuText::escaped(QtStrings::fromUtf8(extension->getName())));
            const std::weak_ptr<SimulationExtension> source = extension;
            connect(item, &QAction::triggered, this,
                    guarded(
                        [this, source] {
                            if (const std::shared_ptr<SimulationExtension> copied = source.lock())
                            {
                                Q_EMIT extensionChosen(
                                    std::shared_ptr<SimulationExtension>(copied->clone()));
                            }
                        },
                        context()));
        }
    }
    if (m_copyMenu != nullptr)
    {
        addMenu(m_copyMenu);
    }
}

}  // namespace QtRocket::Gui

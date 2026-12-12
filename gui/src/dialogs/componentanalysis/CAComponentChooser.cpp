#include "QtRocket/gui/dialogs/componentanalysis/CAComponentChooser.h"

#include <optional>
#include <span>
#include <utility>
#include <vector>

#include <QString>
#include <QStringList>
#include <QWidget>
#include <QtContainerFwd>

#include "QtRocket/componentanalysis/CADataType.h"
#include "QtRocket/componentanalysis/CAParameters.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/dialogs/componentanalysis/ComponentSelectionDialog.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/plot/CAPlotConfiguration.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket::Gui
{

CAComponentChooser::CAComponentChooser(OpenRocketDocument& document, const CAParameters& parameters,
                                       const Preferences& preferences)
  : m_document(&document),
    m_parameters(&parameters),
    m_chooser([&document, &preferences](QWidget* parent, const std::vector<Uuid>& offered,
                                        const std::vector<Uuid>& selected) {
        return ComponentSelectionDialog::choose(parent, document, preferences, offered, selected);
    })
{
}

std::vector<RocketComponent*> CAComponentChooser::offered(const CADataType& type) const
{
    // ComponentAnalysisPlotExportPanel.updateCacheForType(): CADataType.calculateComponentsForType(
    // parameters.getSelectedConfiguration(), type).
    return CADataType::calculateComponentsForType(m_parameters->getSelectedConfiguration(), type);
}

std::vector<Uuid> CAComponentChooser::offeredIds(const CADataType& type) const
{
    std::vector<Uuid> ids;
    for (const RocketComponent* const component : offered(type))
    {
        ids.push_back(component->getId());
    }
    return ids;
}

std::vector<Uuid> CAComponentChooser::retainValid(const CADataType&     type,
                                                  std::span<const Uuid> selected) const
{
    const std::vector<RocketComponent*> components = offered(type);
    return CAPlotConfiguration::retainValidComponentsOrRocket(selected, components);
}

std::optional<std::vector<Uuid>> CAComponentChooser::choose(QWidget* parent, const CADataType& type,
                                                            const std::vector<Uuid>& selected) const
{
    const std::optional<std::vector<Uuid>> chosen = m_chooser(parent, offeredIds(type), selected);
    if (!chosen.has_value())
    {
        return std::nullopt;
    }
    // updateSelectedComponents(): retainValidComponentsOrRocket() of the confirmed selection.
    return retainValid(type, *chosen);
}

QString CAComponentChooser::names(std::span<const Uuid> ids) const
{
    // StringUtils.join(", ", names) of the components' getName().
    const Rocket& rocket = m_document->getRocket();
    QStringList   names;
    for (const Uuid& id : ids)
    {
        const RocketComponent* const component = rocket.findComponent(id);
        names.append(component != nullptr ? QtStrings::fromUtf8(component->getName()) : QString());
    }
    return names.join(QStringLiteral(", "));
}

void CAComponentChooser::setChooser(Chooser chooser)
{
    if (!chooser)
    {
        bug("The component chooser needs a chooser");
    }
    m_chooser = std::move(chooser);
}

}  // namespace QtRocket::Gui

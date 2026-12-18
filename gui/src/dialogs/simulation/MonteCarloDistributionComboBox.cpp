#include "QtRocket/gui/dialogs/simulation/MonteCarloDistributionComboBox.h"

#include <cstddef>
#include <optional>

#include <QComboBox>
#include <QObject>
#include <QStandardItem>
#include <QStandardItemModel>
#include <QString>
#include <QVariant>
#include <QWidget>
#include <Qt>

#include "QtRocket/gui/dialogs/simulation/MonteCarloLabels.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/simulation/montecarlo/MonteCarloDistribution.h"
#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

MonteCarloDistributionComboBox::MonteCarloDistributionComboBox(QWidget* parent) : QComboBox(parent)
{
    for (const MonteCarloDistribution distribution : kAllMonteCarloDistributions)
    {
        addItem(MonteCarloLabels::distribution(distribution), static_cast<int>(distribution));
    }
    setCurrentIndex(indexOf(MonteCarloDistribution::NORMAL));
    connect(this, &QComboBox::currentIndexChanged, this,
            guarded([this](int index) { selectionChanged(index); },
                    QStringLiteral("Distribution selection")));
}

MonteCarloDistributionComboBox::~MonteCarloDistributionComboBox() = default;

void MonteCarloDistributionComboBox::setParameter(std::optional<MonteCarloParameter> parameter)
{
    m_parameter = parameter;
    updateItems();
}

bool MonteCarloDistributionComboBox::isAvailable(MonteCarloDistribution distribution) const noexcept
{
    return !m_parameter.has_value() || isDistributionAvailable(distribution, *m_parameter);
}

bool MonteCarloDistributionComboBox::setSelectedDistribution(MonteCarloDistribution distribution)
{
    if (!isAvailable(distribution))
    {
        return false;
    }
    setCurrentIndex(indexOf(distribution));
    return true;
}

MonteCarloDistribution MonteCarloDistributionComboBox::selectedDistribution() const
{
    const int index = currentIndex();
    if (index < 0 || static_cast<std::size_t>(index) >= kAllMonteCarloDistributions.size())
    {
        bug("MonteCarloDistributionComboBox: nothing selected");
    }
    return kAllMonteCarloDistributions.at(static_cast<std::size_t>(index));
}

int MonteCarloDistributionComboBox::indexOf(MonteCarloDistribution distribution) noexcept
{
    // The items are kAllMonteCarloDistributions, in order.
    return static_cast<int>(distribution);
}

void MonteCarloDistributionComboBox::updateItems()
{
    const auto* const items = qobject_cast<const QStandardItemModel*>(model());
    QTROCKET_ASSERT(items != nullptr);
    for (const MonteCarloDistribution distribution : kAllMonteCarloDistributions)
    {
        QStandardItem* const item = items->item(indexOf(distribution));
        QTROCKET_ASSERT(item != nullptr);
        const bool available = isAvailable(distribution);
        // DistributionListRenderer: shown disabled, with why.
        item->setEnabled(available);
        //: LandingDispersionDlg.distribution.relativeOnly
        item->setToolTip(available ? QString()
                                   : tr("Log-normal applies only to parameters sampled as a "
                                        "relative multiplier, so it is unavailable for this one."));
    }
}

void MonteCarloDistributionComboBox::selectionChanged(int index)
{
    if (m_restoring)
    {
        return;
    }
    if (index >= 0 && static_cast<std::size_t>(index) < kAllMonteCarloDistributions.size() &&
        !isAvailable(kAllMonteCarloDistributions.at(static_cast<std::size_t>(index))))
    {
        // Java's setSelectedItem() refuses it: the selection stays.
        m_restoring = true;
        setCurrentIndex(m_lastIndex);
        m_restoring = false;
        return;
    }
    m_lastIndex = index;
}

}  // namespace QtRocket::Gui

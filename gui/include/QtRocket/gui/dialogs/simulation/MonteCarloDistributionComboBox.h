#pragma once

#include <optional>

#include <QComboBox>
#include <QObject>
#include <QString>

#include "QtRocket/simulation/montecarlo/MonteCarloDistribution.h"
#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"

class QWidget;

namespace QtRocket::Gui
{

/// The distribution editor of OpenRocket's Monte Carlo setup dialog (swing
/// gui/simulation/LandingDispersionDialog.java: DistributionComboBox with its
/// DistributionListRenderer): a combo box that lists every distribution (MonteCarloLabels::
/// distribution(), in kAllMonteCarloDistributions' order) on every row, so that the log-normal
/// one stays discoverable, but refuses to select one the edited row's parameter cannot take
/// (isDistributionAvailable(): a log-normal spread of a parameter that is not relative). Such an
/// item is shown disabled, with the tool tip "Log-normal applies only to parameters sampled as a
/// relative multiplier, so it is unavailable for this one." (relativeOnly), and cannot be chosen:
/// the popup and the keys skip it, setSelectedDistribution() refuses it, and a selection of it by
/// any other way is put back. Without a parameter (setParameter(nullopt), as made) every
/// distribution is available.
///
/// Each item's data (Qt::UserRole) is its distribution as an int.
class MonteCarloDistributionComboBox final : public QComboBox
{
    Q_OBJECT

public:
    /// The combo box, NORMAL selected, without a parameter.
    explicit MonteCarloDistributionComboBox(QWidget* parent = nullptr);
    ~MonteCarloDistributionComboBox() override;
    MonteCarloDistributionComboBox(const MonteCarloDistributionComboBox&)            = delete;
    MonteCarloDistributionComboBox& operator=(const MonteCarloDistributionComboBox&) = delete;
    MonteCarloDistributionComboBox(MonteCarloDistributionComboBox&&)                 = delete;
    MonteCarloDistributionComboBox& operator=(MonteCarloDistributionComboBox&&)      = delete;

    /// The parameter of the row edited (Java's setParameter()), which decides what is available;
    /// nullopt for none. The selection is not changed.
    void setParameter(std::optional<MonteCarloParameter> parameter);
    /// The parameter of the row edited.
    [[nodiscard]] std::optional<MonteCarloParameter> parameter() const noexcept
    {
        return m_parameter;
    }

    /// Whether @p distribution may be selected (Java's isAvailable()).
    [[nodiscard]] bool isAvailable(MonteCarloDistribution distribution) const noexcept;

    /// Selects @p distribution (Java's setSelectedItem()); false, and nothing changes, when it is
    /// not available.
    bool setSelectedDistribution(MonteCarloDistribution distribution);
    /// The distribution selected.
    [[nodiscard]] MonteCarloDistribution selectedDistribution() const;

    /// The item index of @p distribution.
    [[nodiscard]] static int indexOf(MonteCarloDistribution distribution) noexcept;

private:
    /// The items' enabled state and tool tips for the parameter.
    void updateItems();
    /// Puts back the previous selection when the new one is not available.
    void selectionChanged(int index);

    std::optional<MonteCarloParameter> m_parameter;
    /// The last selection that was available: NORMAL's, the first item, as made.
    int m_lastIndex{0};
    /// Set while the combo puts back a selection.
    bool m_restoring{false};
};

}  // namespace QtRocket::Gui

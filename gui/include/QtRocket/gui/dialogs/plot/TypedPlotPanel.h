#pragma once

#include <cstddef>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include <QString>
#include <QWidget>

#include "QtRocket/gui/dialogs/plot/GenericPlotPanel.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/simulation/DataType.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

class DataTypeAdapter;

/// GenericPlotPanel over the configuration type @p C (a PlotConfiguration<T, B>, such as
/// SimulationPlotConfiguration; Java: PlotPanel's generic parameter C): it holds the configuration
/// being edited (getConfiguration()) and the presets, and gives the base its view of them over
/// DataType. A Qt class template cannot declare signals (no Q_OBJECT), so the signal
/// configurationChanged() and every edit are GenericPlotPanel's; this layer only holds and
/// converts. PlotPanel is the simulations' (C = SimulationPlotConfiguration); run 2's CAPlotPanel
/// is TypedPlotPanel<CAPlotConfiguration> (see GenericPlotPanel's class comment).
///
/// The types the base hands over are of the kind of the panel's adapter, which for a well-made
/// panel is the configuration's data type T: a type of another kind is a BugError (DataTypeAdapter
/// checks it; the rows of the configuration are cast back to T).
///
/// Deviations from OpenRocket: as GenericPlotPanel's. The configuration is a value (Java: a clone
/// held by reference); setConfiguration() is public (Java: protected), as the tests and the
/// subclasses set it.
template <class C>
class TypedPlotPanel : public GenericPlotPanel
{
public:
    /// The configuration's data type (Java: T).
    using Type = std::remove_cvref_t<decltype(std::declval<const C&>().getDomainAxisType())>;
    static_assert(std::is_base_of_v<DataType, Type>);
    /// The presets of the preset box, the custom configuration the last.
    using Configurations = std::vector<C>;

    /// The configuration being edited (Java: getConfiguration()).
    [[nodiscard]] const C& getConfiguration() const noexcept { return m_configuration; }

    /// Makes a copy of @p configuration the one being edited (Java's setConfiguration(): see
    /// GenericPlotPanel::adjustConfiguration()), then configurationChanged(). The controls show it
    /// after updatePlots().
    void setConfiguration(const C& configuration)
    {
        m_configuration = configuration;
        adjustConfiguration();
        Q_EMIT configurationChanged();
    }

    /// The presets (the custom configuration last).
    [[nodiscard]] const Configurations& presets() const noexcept { return m_presets; }

    /// The text the preset box shows for @p configuration (GenericPlotPanel::nameText() of its
    /// name and translation key).
    [[nodiscard]] static QString configurationText(const C& configuration)
    {
        return nameText(configuration.getName(), configuration.getNameKey());
    }

protected:
    /// The panel of Java's PlotPanel(typesX, typesY, customConfiguration, presets,
    /// defaultConfiguration, ...), its controls made but not laid out (GenericPlotPanel's
    /// constructor; the subclass calls build()): the configuration a copy of
    /// @p defaultConfiguration (setConfiguration(), whose listeners none has yet: no signal), the
    /// preset box's @p presets, the last of them the custom configuration.
    /// @throws BugError as GenericPlotPanel's constructor, and when @p presets is empty
    TypedPlotPanel(DeferredBuild deferred, const GuiServices& services,
                   const DataTypeAdapter& adapter, XAxisLine xAxisLine, DataTypes typesX,
                   DataTypes typesY, Configurations presets, C defaultConfiguration,
                   QWidget* parent)
      : GenericPlotPanel(deferred, services, adapter, xAxisLine, std::move(typesX),
                         std::move(typesY), parent),
        m_presets(checkedPresets(std::move(presets))),
        m_configuration(std::move(defaultConfiguration))
    {
        adjustConfiguration();
    }

    /// The configuration being edited, to change.
    [[nodiscard]] C& configuration() noexcept { return m_configuration; }

private:
    /// @p presets, checked: not empty (the last is the custom configuration).
    [[nodiscard]] static Configurations checkedPresets(Configurations presets)
    {
        QTROCKET_ASSERT(!presets.empty());
        return presets;
    }

    /// @p type as the configuration's data type.
    /// @throws BugError when it is of another kind
    [[nodiscard]] static const Type& typed(const DataType& type)
    {
        const auto* result = dynamic_cast<const Type*>(&type);
        QTROCKET_ASSERT(result != nullptr);
        return *result;
    }

    // MSVC instantiates a class template's virtual member functions with the class, GCC and Clang
    // only those that are used; each of these compiles for every PlotConfiguration<T, B>.
    // NOLINTBEGIN(portability-template-virtual-member-function): valid for every configuration C
    [[nodiscard]] std::size_t     rowCount() const final { return m_configuration.getDataCount(); }
    [[nodiscard]] const DataType& rowType(std::size_t index) const final
    {
        return m_configuration.getType(index);
    }
    [[nodiscard]] const Unit& rowUnit(std::size_t index) const final
    {
        return m_configuration.getUnit(index);
    }
    [[nodiscard]] int rowAxis(std::size_t index) const final
    {
        return m_configuration.getAxis(index);
    }
    void addRow(const DataType& type) final { m_configuration.addPlotDataType(typed(type)); }
    void setRowType(std::size_t index, const DataType& type) final
    {
        m_configuration.setPlotDataType(index, typed(type));
    }
    void setRowUnit(std::size_t index, const Unit& unit) final
    {
        m_configuration.setPlotDataUnit(index, unit);
    }
    void setRowAxis(std::size_t index, int axis) final
    {
        m_configuration.setPlotDataAxis(index, axis);
    }
    void removeRow(std::size_t index) final { m_configuration.removePlotDataType(index); }
    [[nodiscard]] const DataType& domainType() const final
    {
        return m_configuration.getDomainAxisType();
    }
    [[nodiscard]] const Unit& domainUnit() const final
    {
        return m_configuration.getDomainAxisUnit();
    }
    void setDomainType(const DataType& type) final
    {
        m_configuration.setDomainAxisType(typed(type));
    }
    void setDomainUnit(const Unit& unit) final { m_configuration.setDomainAxisUnit(unit); }
    void nameCustom() final
    {
        m_configuration.setName(std::string(kCustomName), std::string(kCustomNameKey));
    }
    [[nodiscard]] std::size_t presetCount() const final { return m_presets.size(); }
    [[nodiscard]] QString     presetText(std::size_t index) const final
    {
        return configurationText(m_presets.at(index));
    }
    [[nodiscard]] bool isConfigurationNamed(std::size_t index) const final
    {
        return m_presets.at(index).getName() == m_configuration.getName();
    }
    void choosePreset(std::size_t index) final
    {
        C chosen = m_presets.at(index);
        chosen.resetUnits();
        setConfiguration(chosen);
    }
    // NOLINTEND(portability-template-virtual-member-function)

    Configurations m_presets;
    C              m_configuration;
};

}  // namespace QtRocket::Gui

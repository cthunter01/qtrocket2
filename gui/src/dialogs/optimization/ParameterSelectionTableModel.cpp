#include "QtRocket/gui/dialogs/optimization/ParameterSelectionTableModel.h"

#include <algorithm>
#include <cstddef>
#include <limits>
#include <memory>
#include <span>
#include <utility>
#include <vector>

#include <QAbstractTableModel>
#include <QModelIndex>
#include <QObject>
#include <QString>
#include <QVariant>
#include <Qt>

#include "QtRocket/gui/binding/DoubleBinding.h"
#include "QtRocket/gui/binding/ObjectSelection.h"
#include "QtRocket/gui/binding/PropertySource.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/OptimizationText.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/optimization/SimulationModifier.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Signal.h"

namespace QtRocket::Gui
{

namespace
{

[[nodiscard]] bool isBoundColumn(int column) noexcept
{
    return column == ParameterSelectionTableModel::kMinColumn ||
           column == ParameterSelectionTableModel::kMaxColumn;
}

/// The source of the minimum (@p maximum false) or the maximum of a modifier.
[[nodiscard]] DoubleSource boundSource(bool maximum)
{
    if (maximum)
    {
        return DoubleSource::ofObject<SimulationModifier>({
            .get = [](const SimulationModifier& modifier) { return modifier.getMaxValue(); },
            .set = [](SimulationModifier& modifier,
                      const double&       value) { modifier.setMaxValue(value); },
        });
    }
    return DoubleSource::ofObject<SimulationModifier>({
        .get = [](const SimulationModifier& modifier) { return modifier.getMinValue(); },
        .set = [](SimulationModifier& modifier,
                  const double&       value) { modifier.setMinValue(value); },
    });
}

}  // namespace

ParameterSelectionTableModel::ParameterSelectionTableModel(SimulationProvider simulation,
                                                           QObject*           parent)
  : QAbstractTableModel(parent), m_simulation(std::move(simulation))
{
}

ParameterSelectionTableModel::~ParameterSelectionTableModel() = default;

// ------------------------------------------------------------------------------------ the rows

std::shared_ptr<SimulationModifier> ParameterSelectionTableModel::modifierAt(int row) const
{
    if (row < 0 || row >= rowCount())
    {
        return nullptr;
    }
    return m_modifiers.at(static_cast<std::size_t>(row));
}

int ParameterSelectionTableModel::rowOf(const SimulationModifier& modifier) const
{
    for (std::size_t row = 0; row < m_modifiers.size(); ++row)
    {
        if (m_modifiers.at(row)->equals(modifier))
        {
            return static_cast<int>(row);
        }
    }
    return -1;
}

bool ParameterSelectionTableModel::contains(const SimulationModifier& modifier) const
{
    return rowOf(modifier) >= 0;
}

bool ParameterSelectionTableModel::containsAll(
    std::span<const std::shared_ptr<SimulationModifier>> modifiers) const
{
    return std::ranges::all_of(modifiers, [this](const std::shared_ptr<SimulationModifier>& m) {
        return m != nullptr && contains(*m);
    });
}

bool ParameterSelectionTableModel::addModifiers(
    std::span<const std::shared_ptr<SimulationModifier>> modifiers)
{
    std::vector<std::shared_ptr<SimulationModifier>> added = m_modifiers;
    for (const std::shared_ptr<SimulationModifier>& modifier : modifiers)
    {
        if (modifier == nullptr)
        {
            continue;
        }
        // Java: "Attempting to add an already existing simulation modifier" is skipped.
        const bool present =
            std::ranges::any_of(added, [&modifier](const std::shared_ptr<SimulationModifier>& m) {
                return m->equals(*modifier);
            });
        if (!present)
        {
            added.push_back(modifier);
        }
    }
    if (added.size() == m_modifiers.size())
    {
        return false;
    }
    setModifiers(std::move(added));
    return true;
}

bool ParameterSelectionTableModel::removeModifiers(
    std::span<const std::shared_ptr<SimulationModifier>> modifiers)
{
    std::vector<std::shared_ptr<SimulationModifier>> kept = m_modifiers;
    for (const std::shared_ptr<SimulationModifier>& modifier : modifiers)
    {
        if (modifier == nullptr)
        {
            continue;
        }
        // Java's List.remove(): the first equal one.
        const auto found =
            std::ranges::find_if(kept, [&modifier](const std::shared_ptr<SimulationModifier>& m) {
                return m->equals(*modifier);
            });
        if (found != kept.end())
        {
            kept.erase(found);
        }
    }
    if (kept.size() == m_modifiers.size())
    {
        return false;
    }
    setModifiers(std::move(kept));
    return true;
}

void ParameterSelectionTableModel::removeAll()
{
    if (!m_modifiers.empty())
    {
        setModifiers({});
    }
}

void ParameterSelectionTableModel::setModifiers(
    std::vector<std::shared_ptr<SimulationModifier>> modifiers)
{
    if (std::ranges::any_of(modifiers, [](const std::shared_ptr<SimulationModifier>& modifier) {
            return modifier == nullptr;
        }))
    {
        bug("The table of the parameters to optimize was given no modifier");
    }
    beginResetModel();
    m_connections.clear();
    m_modifiers = std::move(modifiers);
    connectModifiers();
    endResetModel();
}

void ParameterSelectionTableModel::refreshValues()
{
    if (!m_modifiers.empty())
    {
        Q_EMIT dataChanged(index(0, 0), index(rowCount() - 1, kColumnCount - 1));
    }
}

const Unit& ParameterSelectionTableModel::unitOf(int row) const
{
    const std::shared_ptr<SimulationModifier> modifier = modifierAt(row);
    if (modifier == nullptr)
    {
        bug("The table of the parameters to optimize has no such row");
    }
    return unitGroup(modifier->getUnitGroup()).getDefaultUnit();
}

std::shared_ptr<DoubleBinding> ParameterSelectionTableModel::cellBinding(
    const QModelIndex& index) const
{
    if (!index.isValid() || index.model() != this || !isBoundColumn(index.column()))
    {
        return nullptr;
    }
    const std::shared_ptr<SimulationModifier> modifier = modifierAt(index.row());
    if (modifier == nullptr)
    {
        return nullptr;
    }
    const UnitGroup& units   = unitGroup(modifier->getUnitGroup());
    auto             binding = std::make_shared<DoubleBinding>(
        ObjectSelection::make<SimulationModifier>(*modifier),
        boundSource(index.column() == kMaxColumn), units, DoubleBinding::Options{});
    binding->setCurrentUnit(units.getDefaultUnit());
    return binding;
}

// ---------------------------------------------------------------------- QAbstractTableModel

int ParameterSelectionTableModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_modifiers.size());
}

int ParameterSelectionTableModel::columnCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : kColumnCount;
}

QVariant ParameterSelectionTableModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.model() != this || index.row() >= rowCount() ||
        index.column() >= kColumnCount || (role != Qt::DisplayRole && role != Qt::EditRole))
    {
        return {};
    }
    const SimulationModifier& modifier = *m_modifiers.at(static_cast<std::size_t>(index.row()));
    if (index.column() == kParameterColumn)
    {
        return parameterText(modifier);
    }
    const Unit&  unit  = unitOf(index.row());
    const double value = siValue(modifier, index.column());
    if (role == Qt::EditRole)
    {
        // Java's getValueAt(): the number in the unit.
        return unit.toUnit(value);
    }
    // Java's DoubleCellRenderer: unit.toStringUnit() of the value converted back from the unit.
    return QtStrings::fromUtf8(unit.toStringUnit(unit.fromUnit(unit.toUnit(value))));
}

QVariant ParameterSelectionTableModel::headerData(int section, Qt::Orientation orientation,
                                                  int role) const
{
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole)
    {
        return {};
    }
    switch (section)
    {
        case kParameterColumn:
            //: GeneralOptimizationDialog.table.col.parameter
            return tr("Parameter");
        case kCurrentColumn:
            //: GeneralOptimizationDialog.table.col.current
            return tr("Current");
        case kMinColumn:
            //: GeneralOptimizationDialog.table.col.min
            return tr("Minimum");
        case kMaxColumn:
            //: GeneralOptimizationDialog.table.col.max
            return tr("Maximum");
        default:
            return {};
    }
}

Qt::ItemFlags ParameterSelectionTableModel::flags(const QModelIndex& index) const
{
    if (!index.isValid())
    {
        return Qt::NoItemFlags;
    }
    if (isBoundColumn(index.column()))
    {
        return Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsEditable;
    }
    return Qt::ItemIsEnabled | Qt::ItemIsSelectable;
}

bool ParameterSelectionTableModel::setData(const QModelIndex& index, const QVariant& value,
                                           int role)
{
    if (role != Qt::EditRole || !index.isValid() || index.model() != this ||
        index.row() >= rowCount() || !isBoundColumn(index.column()))
    {
        return false;
    }
    bool         isNumber = false;
    const double number   = value.toDouble(&isNumber);
    if (!isNumber)
    {
        return false;
    }
    // Java's setValueAt(): the number converted from the row's unit. The modifier's change event
    // shows the row again (modifierChanged()).
    SimulationModifier& modifier = *m_modifiers.at(static_cast<std::size_t>(index.row()));
    const double        si       = unitOf(index.row()).fromUnit(number);
    if (index.column() == kMinColumn)
    {
        modifier.setMinValue(si);
    }
    else
    {
        modifier.setMaxValue(si);
    }
    return true;
}

// -------------------------------------------------------------------------------- private

void ParameterSelectionTableModel::connectModifiers()
{
    m_connections.reserve(m_modifiers.size());
    for (const std::shared_ptr<SimulationModifier>& modifier : m_modifiers)
    {
        const SimulationModifier* const changed = modifier.get();
        m_connections.emplace_back(
            modifier->changed().connect(guarded([this, changed] { modifierChanged(*changed); },
                                                QStringLiteral("Parameters to optimize"))));
    }
}

void ParameterSelectionTableModel::modifierChanged(const SimulationModifier& modifier)
{
    // The table may hold the modifier once only; a modifier equal to it is another row's.
    for (std::size_t row = 0; row < m_modifiers.size(); ++row)
    {
        if (m_modifiers.at(row).get() == &modifier)
        {
            const int changed = static_cast<int>(row);
            Q_EMIT dataChanged(index(changed, 0), index(changed, kColumnCount - 1));
            Q_EMIT rangeChanged(changed);
        }
    }
}

QString ParameterSelectionTableModel::parameterText(const SimulationModifier& modifier) const
{
    const Simulation* const      simulation = m_simulation ? m_simulation() : nullptr;
    const RocketComponent* const component =
        simulation == nullptr
            ? nullptr
            : simulation->getRocket().findComponent(modifier.getRelatedComponent().id);
    if (component == nullptr)
    {
        return OptimizationText::modifierName(modifier);
    }
    // Java: modifier.getRelatedObject().toString() + ": " + modifier.getName().
    return QtStrings::fromUtf8(component->toString()) + QStringLiteral(": ") +
           OptimizationText::modifierName(modifier);
}

double ParameterSelectionTableModel::siValue(const SimulationModifier& modifier, int column) const
{
    switch (column)
    {
        case kMinColumn:
            return modifier.getMinValue();
        case kMaxColumn:
            return modifier.getMaxValue();
        default:
            break;
    }
    const Simulation* const simulation = m_simulation ? m_simulation() : nullptr;
    if (simulation == nullptr)
    {
        return std::numeric_limits<double>::quiet_NaN();
    }
    const Result<double> current = modifier.getCurrentSIValue(*simulation);
    return current.has_value() ? *current : std::numeric_limits<double>::quiet_NaN();
}

}  // namespace QtRocket::Gui

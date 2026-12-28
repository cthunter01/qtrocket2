#include "QtRocket/gui/dialogs/print/PrintTreeModel.h"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <utility>
#include <vector>

#include <QAbstractItemModel>
#include <QList>
#include <QModelIndex>
#include <QObject>
#include <QString>
#include <QVariant>
#include <Qt>
#include <QtTypes>

#include "QtRocket/gui/util/EnumText.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/print/PrintSelection.h"
#include "QtRocket/print/PrintableKind.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/Rocket.h"

namespace QtRocket::Gui
{

PrintTreeModel::PrintTreeModel(Shape shape, const QString& rocketName, std::vector<Stage> stages,
                               QObject* parent)
  : QAbstractItemModel(parent), m_shape(shape), m_stages(std::move(stages))
{
    switch (m_shape)
    {
        case Shape::UNSTAGED:
            buildUnstaged(rocketName);
            break;
        case Shape::STAGED:
            buildStaged(rocketName);
            break;
    }
}

PrintTreeModel::~PrintTreeModel() = default;

std::vector<PrintTreeModel::Stage> PrintTreeModel::stagesOf(const Rocket& rocket)
{
    std::vector<Stage> stages;
    for (const AxialStage* const stage : rocket.getStageList())
    {
        stages.push_back(
            {.number = stage->getStageNumber(), .name = QtStrings::fromUtf8(stage->getName())});
    }
    return stages;
}

// ------------------------------------------------------------------------------------ the rows

std::size_t PrintTreeModel::append(std::optional<std::size_t> parent, const QString& text)
{
    const std::size_t         place    = m_rows.size();
    std::vector<std::size_t>& siblings = parent.has_value() ? m_rows[*parent].children : m_topLevel;
    Row                       row;
    row.text   = text;
    row.parent = parent;
    row.row    = static_cast<int>(siblings.size());
    siblings.push_back(place);
    m_rows.push_back(std::move(row));
    return place;
}

void PrintTreeModel::appendKind(std::optional<std::size_t> parent, PrintableKind kind,
                                std::optional<int> stage)
{
    Row& row   = m_rows[append(parent, printableKindText(kind))];
    row.kind   = kind;
    row.stage  = stage;
    row.ticked = isInitiallySelected(kind);
}

void PrintTreeModel::buildUnstaged(const QString& rocketName)
{
    // RocketPrintTree.create(rocketName): the rocket's row with createPrintTreeNode(false).
    const std::size_t rocket = append(std::nullopt, rocketName);
    for (const PrintableKind kind : kAllPrintableKinds)
    {
        appendKind(rocket, kind, std::nullopt);
    }
}

void PrintTreeModel::buildStaged(const QString& rocketName)
{
    // RocketPrintTree.create(rocketName, stages): the rocket's row for more than one stage alone.
    std::optional<std::size_t> top;
    if (m_stages.size() > 1)
    {
        top = append(std::nullopt, rocketName);
    }
    for (const Stage& stage : m_stages)
    {
        const std::size_t place = append(top, stage.name);
        m_rows[place].stage     = stage.number;
        for (const PrintableKind kind : kAllPrintableKinds)
        {
            if (isStageSpecific(kind))
            {
                appendKind(place, kind, stage.number);
            }
        }
    }
    for (const PrintableKind kind : unstagedPrintableKinds())
    {
        appendKind(top, kind, std::nullopt);
    }
}

std::optional<std::size_t> PrintTreeModel::placeOf(const QModelIndex& index) const noexcept
{
    if (!index.isValid() || index.model() != this || index.internalId() >= m_rows.size())
    {
        return std::nullopt;
    }
    return std::size_t{index.internalId()};
}

QModelIndex PrintTreeModel::indexAt(std::size_t place) const
{
    return createIndex(m_rows[place].row, 0, quintptr{place});
}

const std::vector<std::size_t>& PrintTreeModel::childrenOf(std::optional<std::size_t> parent) const
{
    return parent.has_value() ? m_rows[*parent].children : m_topLevel;
}

// ------------------------------------------------------------------------- QAbstractItemModel

QModelIndex PrintTreeModel::index(int row, int column, const QModelIndex& parent) const
{
    const std::optional<std::size_t> parentPlace = placeOf(parent);
    if (column != 0 || row < 0 || (parent.isValid() && !parentPlace.has_value()))
    {
        return {};
    }
    const std::vector<std::size_t>& children = childrenOf(parentPlace);
    const auto                      number   = static_cast<std::size_t>(row);
    return number < children.size() ? indexAt(children[number]) : QModelIndex();
}

QModelIndex PrintTreeModel::parent(const QModelIndex& child) const
{
    const std::optional<std::size_t> place = placeOf(child);
    const std::optional<std::size_t> above =
        place.has_value() ? m_rows[*place].parent : std::nullopt;
    return above.has_value() ? indexAt(*above) : QModelIndex();
}

int PrintTreeModel::rowCount(const QModelIndex& parent) const
{
    const std::optional<std::size_t> place = placeOf(parent);
    if (parent.isValid() && !place.has_value())
    {
        return 0;
    }
    return static_cast<int>(childrenOf(place).size());
}

int PrintTreeModel::columnCount(const QModelIndex& /*parent*/) const
{
    return 1;
}

QVariant PrintTreeModel::data(const QModelIndex& index, int role) const
{
    const std::optional<std::size_t> place = placeOf(index);
    if (!place.has_value())
    {
        return {};
    }
    switch (role)
    {
        case Qt::DisplayRole:
            return m_rows[*place].text;
        case Qt::CheckStateRole:
            return static_cast<int>(tickedAt(*place) ? Qt::Checked : Qt::Unchecked);
        default:
            return {};
    }
}

bool PrintTreeModel::setData(const QModelIndex& index, const QVariant& value, int role)
{
    const std::optional<std::size_t> place = placeOf(index);
    bool                             isInt = false;
    const int                        state = value.toInt(&isInt);
    if (!place.has_value() || role != Qt::CheckStateRole || !isInt ||
        (state != static_cast<int>(Qt::Checked) && state != static_cast<int>(Qt::Unchecked)))
    {
        return false;
    }
    const std::vector<bool> before = shownTicks();
    setTicked(*place, state == static_cast<int>(Qt::Checked));
    const std::vector<bool> after = shownTicks();
    if (after == before)
    {
        return true;
    }
    for (std::size_t changed = 0; changed < after.size(); ++changed)
    {
        if (after[changed] != before[changed])
        {
            const QModelIndex row = indexAt(changed);
            Q_EMIT dataChanged(row, row, {Qt::CheckStateRole});
        }
    }
    Q_EMIT ticksChanged();
    return true;
}

Qt::ItemFlags PrintTreeModel::flags(const QModelIndex& index) const
{
    if (!placeOf(index).has_value())
    {
        return Qt::NoItemFlags;
    }
    return Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable;
}

// ------------------------------------------------------------------------------------ the ticks

std::optional<PrintableKind> PrintTreeModel::kindOf(const QModelIndex& index) const
{
    const std::optional<std::size_t> place = placeOf(index);
    return place.has_value() ? m_rows[*place].kind : std::nullopt;
}

std::optional<int> PrintTreeModel::stageOf(const QModelIndex& index) const
{
    const std::optional<std::size_t> place = placeOf(index);
    return place.has_value() ? m_rows[*place].stage : std::nullopt;
}

bool PrintTreeModel::isTicked(const QModelIndex& index) const
{
    const std::optional<std::size_t> place = placeOf(index);
    return place.has_value() && tickedAt(*place);
}

bool PrintTreeModel::tickedAt(std::size_t place) const
{
    // A row without a kind (the rocket's, a stage's) always has rows below it.
    const Row& row = m_rows[place];
    if (row.kind.has_value())
    {
        return row.ticked;
    }
    return std::ranges::all_of(row.children, [this](std::size_t child) { return tickedAt(child); });
}

std::vector<bool> PrintTreeModel::shownTicks() const
{
    std::vector<bool> ticks;
    ticks.reserve(m_rows.size());
    for (std::size_t place = 0; place < m_rows.size(); ++place)
    {
        ticks.push_back(tickedAt(place));
    }
    return ticks;
}

void PrintTreeModel::setTicked(std::size_t place, bool ticked)
{
    Row& row = m_rows[place];
    if (row.kind.has_value())
    {
        row.ticked = ticked;
        return;
    }
    for (const std::size_t child : row.children)
    {
        setTicked(child, ticked);
    }
}

bool PrintTreeModel::anyTicked() const noexcept
{
    return std::ranges::any_of(m_rows,
                               [](const Row& row) { return row.kind.has_value() && row.ticked; });
}

PrintSelection PrintTreeModel::selection() const
{
    PrintSelection selection;
    for (const Row& row : m_rows)
    {
        if (row.kind.has_value() && row.ticked)
        {
            addTo(selection, *row.kind, row.stage);
        }
    }
    return selection;
}

void PrintTreeModel::addTo(PrintSelection& selection, PrintableKind kind,
                           std::optional<int> stage) const
{
    // With its row's stage; nullopt for the kinds that are not stage specific and, in the unstaged
    // tree, for all.
    selection.add(stage, kind);
    if (m_shape == Shape::UNSTAGED && isStageSpecific(kind))
    {
        for (const Stage& every : m_stages)
        {
            selection.add(every.number, kind);
        }
    }
}

}  // namespace QtRocket::Gui

#include "QtRocket/gui/dialogs/plot/GenericPlotPanel.h"

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include <QComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QString>
#include <QStringList>
#include <QVBoxLayout>
#include <QWidget>
#include <Qt>
#include <QtContainerFwd>

#include "QtRocket/gui/dialogs/plot/PlotTypeSelector.h"
#include "QtRocket/gui/util/EnumText.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/DataTypeAdapter.h"
#include "QtRocket/gui/widgets/DataTypeComboBox.h"
#include "QtRocket/gui/widgets/UnitSelector.h"
#include "QtRocket/simulation/DataType.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

namespace
{

constexpr int kRelatedGap   = PlotTypeSelector::kRelatedGap;
constexpr int kUnrelatedGap = PlotTypeSelector::kUnrelatedGap;
constexpr int kParagraphGap = PlotTypeSelector::kParagraphGap;
constexpr int kUnitMinWidth = PlotTypeSelector::kUnitSelectorWidth;
/// MigLayout's insets of a panel ("ins n": 6 px under OpenRocket on Linux).
constexpr int kPanelInset = 6;

/// @p types, checked: not empty and no null type.
[[nodiscard]] GenericPlotPanel::DataTypes checkedTypes(GenericPlotPanel::DataTypes types)
{
    QTROCKET_ASSERT(!types.empty());
    for (const DataType* type : types)
    {
        QTROCKET_ASSERT(type != nullptr);
    }
    return types;
}

/// A line of the panel: a widget whose layout lays its children out side by side, kRelatedGap
/// apart, without margins.
[[nodiscard]] QHBoxLayout* lineLayout(QWidget* line)
{
    auto* layout = makeChild<QHBoxLayout>(line);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(kRelatedGap);
    return layout;
}

/// A column of the panel: a widget whose layout lays its children out one below the other,
/// kRelatedGap apart, without margins.
[[nodiscard]] QVBoxLayout* columnLayout(QWidget* column)
{
    auto* layout = makeChild<QVBoxLayout>(column);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(kRelatedGap);
    return layout;
}

}  // namespace

GenericPlotPanel::GenericPlotPanel(DeferredBuild /*deferred*/, const GuiServices& services,
                                   const DataTypeAdapter& adapter, XAxisLine xAxisLine,
                                   DataTypes typesX, DataTypes typesY, QWidget* parent)
  : QWidget(parent),
    m_services(services),
    m_adapter(&adapter),
    m_typesX(checkedTypes(std::move(typesX))),
    m_typesY(checkedTypes(std::move(typesY))),
    m_presetBox(makeChild<QComboBox>(this)),
    m_domainTypeSelector(xAxisLine == XAxisLine::SHOWN
                             ? makeChild<DataTypeComboBox>(this, adapter, m_typesX)
                             : nullptr),
    // The domain's unit group once build() knows the configuration.
    m_domainUnitSelector(xAxisLine == XAxisLine::SHOWN
                             ? makeChild<UnitSelector>(this, m_typesX.front()->getUnitGroup())
                             : nullptr),
    m_typeSelectorScroll(makeChild<QScrollArea>(this)),
    m_typeSelectorPanel(makeChild<QWidget>(this)),
    m_typeSelectorLayout(makeChild<QVBoxLayout>(m_typeSelectorPanel)),
    //: simplotpanel.but.NewYaxisplottype
    m_newYAxisButton(makeChild<QPushButton>(this, tr("New Y axis plot type")))
{
    m_presetBox->setObjectName(QStringLiteral("configurationSelector"));
    if (m_domainTypeSelector != nullptr)
    {
        m_domainTypeSelector->setObjectName(QStringLiteral("domainTypeSelector"));
        m_domainUnitSelector->setObjectName(QStringLiteral("domainUnitSelector"));
        m_domainUnitSelector->setMinimumWidth(kUnitMinWidth);
    }

    //// Y axis selector panel: the rows from the top, MigLayout("gapy rel") with a panel's insets.
    m_typeSelectorPanel->setObjectName(QStringLiteral("typeSelectorPanel"));
    m_typeSelectorLayout->setContentsMargins(kPanelInset, kPanelInset, kPanelInset, kPanelInset);
    m_typeSelectorLayout->setSpacing(kRelatedGap);
    m_typeSelectorLayout->addStretch(1);
    m_typeSelectorScroll->setObjectName(QStringLiteral("typeSelectorScroll"));
    m_typeSelectorScroll->setWidgetResizable(true);
    m_typeSelectorScroll->setWidget(m_typeSelectorPanel);

    //// New Y axis plot type
    m_newYAxisButton->setObjectName(QStringLiteral("newYAxisBtn"));
    m_newYAxisButton->setAutoDefault(false);
    connect(m_newYAxisButton, &QPushButton::clicked, this,
            guarded([this] { newYAxisPlotType(); }, QStringLiteral("New Y axis plot type")));
}

GenericPlotPanel::~GenericPlotPanel() = default;

void GenericPlotPanel::fillPresetBox()
{
    for (std::size_t i = 0; i < presetCount(); ++i)
    {
        m_presetBox->addItem(presetText(i));
    }
    // The preset of the configuration's name, the last one of that name (Java's loop); the first
    // when none has it (DefaultComboBoxModel selects its first item).
    for (std::size_t i = 0; i < presetCount(); ++i)
    {
        if (isConfigurationNamed(i))
        {
            m_presetBox->setCurrentIndex(static_cast<int>(i));
        }
    }
    connect(m_presetBox, &QComboBox::currentIndexChanged, this,
            guarded([this](int index) { presetSelected(index); },
                    QStringLiteral("Preset plot configurations")));
}

void GenericPlotPanel::fillXAxisLine()
{
    m_domainTypeSelector->setSelectedType(&domainType());
    connect(m_domainTypeSelector, &DataTypeComboBox::selectedTypeChanged, this,
            guarded([this] { domainTypeSelected(); }, QStringLiteral("X axis type")));
    m_domainUnitSelector->setUnitGroup(domainType().getUnitGroup());
    m_domainUnitSelector->setSelectedUnit(domainUnit());
    connect(m_domainUnitSelector, &UnitSelector::unitSelected, this,
            guarded([this] { domainUnitSelected(); }, QStringLiteral("X axis unit")));
}

void GenericPlotPanel::build(const Extras& extras)
{
    QTROCKET_ASSERT(!m_built);
    m_built = true;
    QTROCKET_ASSERT(hasXAxisLine() || extras.xWidgets.empty());
    for (const QWidget* widget : extras.xWidgets)
    {
        QTROCKET_ASSERT(widget != nullptr);
    }
    for (const QWidget* widget : extras.yWidgets)
    {
        QTROCKET_ASSERT(widget != nullptr);
    }

    fillPresetBox();
    if (hasXAxisLine())
    {
        fillXAxisLine();
    }

    // MigLayout("fill, ins n n 0 n"): a panel's insets but at the bottom.
    auto* layout = columnLayout(this);
    layout->setContentsMargins(kPanelInset, kPanelInset, kPanelInset, 0);

    //// Preset plot configurations:  ("spanx, split"; the box "growx, wrap 20lp")
    auto* presetLine = makeChild<QWidget>(this);
    presetLine->setObjectName(QStringLiteral("presetLine"));
    QHBoxLayout* presetLayout = lineLayout(presetLine);
    //: simplotpanel.lbl.Presetplotconf
    presetLayout->addWidget(makeChild<QLabel>(presetLine, tr("Preset plot configurations:")));
    presetLayout->addWidget(m_presetBox, 1);
    layout->addWidget(presetLine);
    layout->addSpacing(kPresetGap - kRelatedGap);

    auto* separator = makeChild<QFrame>(this);
    separator->setObjectName(QStringLiteral("separator"));
    separator->setFrameShape(QFrame::HLine);
    separator->setFrameShadow(QFrame::Sunken);
    layout->addWidget(separator);

    layOutXAxisLine(*layout, extras.xWidgets);
    layOutYAxisArea(*layout, extras.yWidgets);

    //// New Y axis plot type  ("spanx, pushx, left")
    layout->addWidget(m_newYAxisButton, 0, Qt::AlignLeft);
}

void GenericPlotPanel::layOutXAxisLine(QVBoxLayout& layout, const std::vector<QWidget*>& xWidgets)
{
    if (!hasXAxisLine())
    {
        return;  // Java's CAPlotPanel: addXAxisSelector() adds nothing
    }
    //// X axis type:  (one split cell: the components' own gaps, "gapright unrel" between them)
    auto* xLine = makeChild<QWidget>(this);
    xLine->setObjectName(QStringLiteral("xAxisLine"));
    QHBoxLayout* xLayout = lineLayout(xLine);
    //: simplotpanel.lbl.Xaxistype
    xLayout->addWidget(makeChild<QLabel>(xLine, tr("X axis type:")));
    // Keep long localized data type names from determining the dialog width ("width 200lp!").
    xLayout->addWidget(m_domainTypeSelector);
    xLayout->addSpacing(kUnrelatedGap - kRelatedGap);
    //: simplotpanel.lbl.Unit
    xLayout->addWidget(makeChild<QLabel>(xLine, tr("Unit:")));
    xLayout->addWidget(m_domainUnitSelector);
    xLayout->addSpacing(kUnrelatedGap - kRelatedGap);
    if (xWidgets.empty())
    {
        xLayout->addStretch(1);
        layout.addWidget(xLine);
        layout.addSpacing(kUnrelatedGap - kRelatedGap);
    }
    else
    {
        xLayout->addWidget(xWidgets.front(), 1);
        layout.addWidget(xLine);
        for (std::size_t i = 1; i < xWidgets.size(); ++i)
        {
            layout.addSpacing(kUnrelatedGap - kRelatedGap);
            layout.addWidget(xWidgets[i]);
        }
    }
}

void GenericPlotPanel::layOutYAxisArea(QVBoxLayout& layout, const std::vector<QWidget*>& yWidgets)
{
    //// Y axis types:  ("pushy, wmin 400lp, grow 100", beside the extras "gapright para")
    auto* yArea = makeChild<QWidget>(this);
    yArea->setObjectName(QStringLiteral("yAxisArea"));
    QHBoxLayout* yAreaLayout = lineLayout(yArea);
    auto*        yPanel      = makeChild<QWidget>(yArea);
    yPanel->setObjectName(QStringLiteral("yPanel"));
    yPanel->setMinimumWidth(kYPanelMinimumWidth);
    QVBoxLayout* yLayout = columnLayout(yPanel);
    //: simplotpanel.lbl.Yaxistypes
    yLayout->addWidget(makeChild<QLabel>(yPanel, tr("Y axis types:")));
    yLayout->addWidget(m_typeSelectorScroll, 1);
    yAreaLayout->addWidget(yPanel, 1);
    if (!yWidgets.empty())
    {
        yAreaLayout->addSpacing(kParagraphGap);
        auto* extraYPanel = makeChild<QWidget>(yArea);
        extraYPanel->setObjectName(QStringLiteral("extraYPanel"));
        QVBoxLayout* extraLayout = columnLayout(extraYPanel);
        for (QWidget* widget : yWidgets)
        {
            extraLayout->addWidget(widget);
        }
        // Fill up the rest of the vertical space.
        extraLayout->addStretch(1);
        yAreaLayout->addWidget(extraYPanel, 1);
    }
    layout.addWidget(yArea, 1);
}

bool GenericPlotPanel::contains(const DataTypes& types, const DataType& type) const
{
    return std::ranges::any_of(types, [this, &type](const DataType* candidate) {
        return m_adapter->equals(*candidate, type);
    });
}

void GenericPlotPanel::adjustConfiguration()
{
    bool modified = false;
    if (!contains(m_typesX, domainType()))
    {
        setDomainType(*m_typesX.front());
        modified = true;
    }
    for (std::size_t i = 0; i < rowCount();)
    {
        if (!contains(m_typesY, rowType(i)))
        {
            removeRow(i);
            modified = true;
        }
        else
        {
            ++i;
        }
    }
    if (modified)
    {
        nameCustom();
    }
}

void GenericPlotPanel::setToCustom()
{
    const Modifying modifying(*this);
    nameCustom();
    m_presetBox->setCurrentIndex(static_cast<int>(customIndex()));
}

void GenericPlotPanel::updatePlots()
{
    if (hasXAxisLine())
    {
        m_domainTypeSelector->setSelectedType(&domainType());
        m_domainUnitSelector->setUnitGroup(domainType().getUnitGroup());
        m_domainUnitSelector->setSelectedUnit(domainUnit());
    }

    // typeSelectorPanel.removeAll(): the old rows go (a row's own button may be what called this).
    for (PlotTypeSelector* old : m_selectors)
    {
        old->hide();
        m_typeSelectorLayout->removeWidget(old);
        old->deleteLater();
    }
    m_selectors.clear();
    for (std::size_t i = 0; i < rowCount(); ++i)
    {
        PlotTypeSelector* selector =
            createSelector(i, rowType(i), rowUnit(i), rowAxis(i), m_typeSelectorPanel);
        QTROCKET_ASSERT(selector != nullptr);
        m_selectors.push_back(selector);
        addSelectionListeners(*selector, i);
        // "wrap": one below the other, as wide as it is, before the stretch below the rows.
        m_typeSelectorLayout->insertWidget(static_cast<int>(i), selector, 0,
                                           Qt::AlignLeft | Qt::AlignTop);
    }
}

void GenericPlotPanel::newYAxisPlotType()
{
    if (rowCount() >= kMaximumPlots)
    {
        m_services.prompts().showMessage(
            this, {.severity = UserPrompts::Severity::ERROR,
                   //: simplotpanel.OptionPane.lbl2
                   .title = tr("Cannot add plot"),
                   //: simplotpanel.OptionPane.lbl1
                   .lines = QStringList{tr("A maximum of 15 plots is allowed.")}});
        return;
    }

    // Select new type smartly
    const DataType* type = nullptr;
    for (const DataType* candidate : m_typesY)
    {
        bool used = m_adapter->equals(domainType(), *candidate);
        for (std::size_t i = 0; !used && i < rowCount(); ++i)
        {
            used = m_adapter->equals(rowType(i), *candidate);
        }
        if (!used)
        {
            type = candidate;
            break;
        }
    }
    if (type == nullptr)
    {
        type = m_typesY.front();
    }

    // Add new type
    addRow(*type);
    setToCustom();
    updatePlots();
}

PlotTypeSelector& GenericPlotPanel::selector(std::size_t index) const
{
    QTROCKET_ASSERT(index < m_selectors.size());
    return *m_selectors[index];
}

DataTypeComboBox& GenericPlotPanel::domainTypeSelector() const
{
    QTROCKET_ASSERT(m_domainTypeSelector != nullptr);
    return *m_domainTypeSelector;
}

UnitSelector& GenericPlotPanel::domainUnitSelector() const
{
    QTROCKET_ASSERT(m_domainUnitSelector != nullptr);
    return *m_domainUnitSelector;
}

QString GenericPlotPanel::nameText(const std::string& name, const std::string& nameKey)
{
    return nameKey.empty() ? QtStrings::fromUtf8(name) : translatedEnumText(nameKey, name);
}

PlotTypeSelector* GenericPlotPanel::createSelector(std::size_t index, const DataType& type,
                                                   const Unit& unit, int axis, QWidget* parent)
{
    return makeChild<PlotTypeSelector>(parent, index, type, &unit, axis, *m_adapter, m_typesY,
                                       true);
}

void GenericPlotPanel::addSelectionListeners(PlotTypeSelector& selector, std::size_t index)
{
    // Type
    connect(&selector.typeSelector(), &DataTypeComboBox::selectedTypeChanged, &selector,
            guarded([this, &selector, index] { typeSelected(selector, index); },
                    QStringLiteral("Y axis type")));
    // Unit
    connect(&selector.unitSelector(), &UnitSelector::unitSelected, &selector,
            guarded([this, &selector, index] { unitSelected(selector, index); },
                    QStringLiteral("Y axis unit")));
    // Axis
    connect(&selector.axisSelector(), &QComboBox::currentIndexChanged, &selector,
            guarded([this, &selector, index] { axisSelected(selector, index); },
                    QStringLiteral("Y axis")));
    // Remove button
    connect(&selector.removeButton(), &QPushButton::clicked, &selector,
            guarded([this, index] { removeSelected(index); }, QStringLiteral("Remove this plot")));
}

void GenericPlotPanel::presetSelected(int index)
{
    if (isModifying() || index < 0 || static_cast<std::size_t>(index) == customIndex())
    {
        return;
    }
    const Modifying modifying(*this);
    choosePreset(static_cast<std::size_t>(index));
    updatePlots();
}

void GenericPlotPanel::domainTypeSelected()
{
    if (isModifying())
    {
        return;
    }
    const DataType* type = m_domainTypeSelector->selectedDataType();
    if (type == nullptr)
    {
        return;
    }
    setDomainType(*type);
    m_domainUnitSelector->setUnitGroup(type->getUnitGroup());
    m_domainUnitSelector->setSelectedUnit(domainUnit());
    setToCustom();
}

void GenericPlotPanel::domainUnitSelected()
{
    if (isModifying())
    {
        return;
    }
    setDomainUnit(m_domainUnitSelector->getSelectedUnit());
}

void GenericPlotPanel::typeSelected(PlotTypeSelector& selector, std::size_t index)
{
    const DataType* type = selector.selectedDataType();
    if (isModifying() || type == nullptr)
    {
        return;
    }
    setRowType(index, *type);
    selector.setUnitGroup(type->getUnitGroup());
    setRowUnit(index, selector.selectedUnit());
    setToCustom();
}

void GenericPlotPanel::unitSelected(PlotTypeSelector& selector, std::size_t index)
{
    if (isModifying())
    {
        return;
    }
    setRowUnit(index, selector.selectedUnit());
}

void GenericPlotPanel::axisSelected(PlotTypeSelector& selector, std::size_t index)
{
    if (isModifying())
    {
        return;
    }
    setRowAxis(index, selector.selectedAxis());
}

void GenericPlotPanel::removeSelected(std::size_t index)
{
    removeRow(index);
    setToCustom();
    updatePlots();
}

}  // namespace QtRocket::Gui

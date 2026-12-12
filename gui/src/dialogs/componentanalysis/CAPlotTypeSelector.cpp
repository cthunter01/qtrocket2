#include "QtRocket/gui/dialogs/componentanalysis/CAPlotTypeSelector.h"

#include <cstddef>
#include <utility>
#include <vector>

#include <QObject>
#include <QWidget>

#include "QtRocket/componentanalysis/CADataType.h"
#include "QtRocket/gui/dialogs/componentanalysis/CAComponentChoice.h"
#include "QtRocket/gui/dialogs/componentanalysis/CAComponentChooser.h"
#include "QtRocket/gui/dialogs/plot/PlotTypeSelector.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/widgets/CADataTypeAdapter.h"
#include "QtRocket/simulation/DataType.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket::Gui
{

CAPlotTypeSelector::CAPlotTypeSelector(std::size_t plotIndex, const CADataType& type,
                                       const Unit* unit, int position,
                                       const std::vector<const DataType*>& availableTypes,
                                       const CAComponentChooser&           chooser,
                                       std::vector<Uuid> components, QWidget* parent)
  : PlotTypeSelector(plotIndex, type, unit, position, CADataTypeAdapter::instance(), availableTypes,
                     false, parent),
    m_chooser(&chooser),
    m_choice(makeChild<CAComponentChoice>(this, CAComponentChoice::Kind::PLOT_ROW, chooser, type,
                                          std::move(components)))
{
    // Java: the component selector panel on the first line ("growx, gapleft para, gapright
    // para"), then the remove button.
    addFirstLineWidget(m_choice);
    addRemoveButton();
    connect(m_choice, &CAComponentChoice::componentsChosen, this,
            &CAPlotTypeSelector::componentsSelected);
}

CAPlotTypeSelector::~CAPlotTypeSelector() = default;

const std::vector<Uuid>& CAPlotTypeSelector::selectedComponents() const noexcept
{
    return m_choice->components();
}

void CAPlotTypeSelector::typeChanged()
{
    const DataType* const selected = selectedDataType();
    if (selected == nullptr)
    {
        return;
    }
    const auto* const type = dynamic_cast<const CADataType*>(selected);
    QTROCKET_ASSERT(type != nullptr);
    m_choice->setChoice(*type, m_chooser->retainValid(*type, m_choice->components()));
    Q_EMIT componentsSelected();
}

}  // namespace QtRocket::Gui

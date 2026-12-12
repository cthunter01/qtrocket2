#pragma once

#include <cstddef>
#include <vector>

#include <QObject>
#include <QWidget>

#include "QtRocket/gui/dialogs/plot/PlotTypeSelector.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket
{
class CADataType;
class DataType;
class Unit;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class CAComponentChoice;
class CAComponentChooser;

/// One Y axis row of the component analysis' plot panel (OpenRocket's CAPlotTypeSelector, swing
/// gui/dialogs/componentanalysis/): a PlotTypeSelector of the component analysis' data types
/// (CADataTypeAdapter: their names without HTML tags, Java's getDisplayString()), with the
/// components chosen for the row (CAComponentChoice: "Select components" above their names) on its
/// first line after the axis box, then the remove button.
///
/// The row shows and picks; the panel (CAPlotPanel) keeps the configuration: it makes the row with
/// the row's components retained for its type (Java's constructor: updateSelectedComponents(),
/// which writes them into the configuration), and listens to componentsSelected(), which tells of
/// a choice confirmed in the chooser and of the components a new type keeps (typeChanged(),
/// Java's ActionListener on its type box: retainValidComponentsOrRocket() of the choice for the
/// components the new type has).
///
/// The chooser must outlive the row.
class CAPlotTypeSelector final : public PlotTypeSelector
{
    Q_OBJECT

public:
    /// The row @p plotIndex of @p type of @p availableTypes in @p unit on @p position (as
    /// PlotTypeSelector's), its components @p components (retained for @p type by the caller),
    /// chosen with @p chooser.
    CAPlotTypeSelector(std::size_t plotIndex, const CADataType& type, const Unit* unit,
                       int position, const std::vector<const DataType*>& availableTypes,
                       const CAComponentChooser& chooser, std::vector<Uuid> components,
                       QWidget* parent);
    ~CAPlotTypeSelector() override;
    CAPlotTypeSelector(const CAPlotTypeSelector&)            = delete;
    CAPlotTypeSelector& operator=(const CAPlotTypeSelector&) = delete;
    CAPlotTypeSelector(CAPlotTypeSelector&&)                 = delete;
    CAPlotTypeSelector& operator=(CAPlotTypeSelector&&)      = delete;

    /// The components chosen (Java: getSelectedComponents()).
    [[nodiscard]] const std::vector<Uuid>& selectedComponents() const noexcept;

    /// The components' choice: its button and the names shown.
    [[nodiscard]] CAComponentChoice& componentChoice() const noexcept { return *m_choice; }

    /// The row's type changed (Java's ActionListener on the type box, called after the panel's
    /// own listeners): the components the selected type keeps (retainValidComponentsOrRocket()
    /// of the choice for the components the type has now) become the choice, and
    /// componentsSelected() tells of them. Nothing without a selected type.
    void typeChanged();

Q_SIGNALS:
    /// The components chosen changed: a choice confirmed in the chooser, or the components a new
    /// type kept (Java: ComponentSelectionListener.componentsSelected()).
    void componentsSelected();

private:
    const CAComponentChooser* m_chooser;
    CAComponentChoice*        m_choice;
};

}  // namespace QtRocket::Gui

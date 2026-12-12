#pragma once

#include <optional>
#include <vector>

#include <QDialog>
#include <QObject>

#include "QtRocket/util/Uuid.h"

class QPushButton;
class QWidget;

namespace QtRocket
{
class OpenRocketDocument;
class Preferences;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class SelectableComponentTreeView;

/// The component analysis' component chooser (OpenRocket's ComponentSelectionDialog, swing
/// gui/dialogs/componentanalysis/): the components a row of the Plot / Export tab's plot, or a
/// variable of its export, shows, picked in the design's tree. Titled "Select Components", modal,
/// 400 x 500 pixels: the tree (tree/SelectableComponentTreeView, "componentTree": the design's
/// rocket with the components offered enabled and the others greyed, a click toggling a row, no
/// drag and drop: OpenRocket bug 134) above a row of the buttons "Confirm selection"
/// ("confirmButton") and "Cancel" ("cancelButton"), centred.
///
/// Confirm selection closes it with the components selected, in the order they were selected
/// (none selected is an empty list, which its caller turns into the rocket:
/// CAPlotConfiguration::retainValidComponentsOrRocket()); Cancel and the window's close button
/// close it without (Java's showDialog() returns null), and so does Escape (QDialog's).
///
/// Deviations from OpenRocket:
/// - The title, "Select Components", a literal Java does not translate, goes through tr().
/// - Escape closes it as Cancel does; OpenRocket's chooser has no key for it.
/// - It is modal to its window (Qt's application-modal QDialog::exec(); Java: APPLICATION_MODAL,
///   the same), placed by Qt over its parent (Java: setLocationRelativeTo(owner)).
/// - The components are given and given back by id (Java: RocketComponents), so that a chooser
///   left open across a change of the design never holds a component that has gone.
class ComponentSelectionDialog final : public QDialog
{
    Q_OBJECT

public:
    /// Java's setSize(400, 500).
    static constexpr int kWidth  = 400;
    static constexpr int kHeight = 500;

    /// The chooser of @p document's components (the document and @p preferences must outlive it),
    /// offering the components with the ids @p offered, with those of @p initialSelection that are
    /// offered selected in their order.
    ComponentSelectionDialog(OpenRocketDocument& document, const Preferences& preferences,
                             const std::vector<Uuid>& offered,
                             const std::vector<Uuid>& initialSelection, QWidget* parent);
    ~ComponentSelectionDialog() override;
    ComponentSelectionDialog(const ComponentSelectionDialog&)            = delete;
    ComponentSelectionDialog& operator=(const ComponentSelectionDialog&) = delete;
    ComponentSelectionDialog(ComponentSelectionDialog&&)                 = delete;
    ComponentSelectionDialog& operator=(ComponentSelectionDialog&&)      = delete;

    /// Shows a chooser over @p parent (ModalDialog: it may go with its parent while it is open)
    /// and returns when it closes (Java: new ComponentSelectionDialog(...).showDialog()): the ids
    /// confirmed, in the order they were selected (possibly none), or nullopt when it was not
    /// confirmed.
    [[nodiscard]] static std::optional<std::vector<Uuid>> choose(
        QWidget* parent, OpenRocketDocument& document, const Preferences& preferences,
        const std::vector<Uuid>& offered, const std::vector<Uuid>& initialSelection);

    /// The components confirmed: set by Confirm selection, nullopt before and after Cancel.
    [[nodiscard]] const std::optional<std::vector<Uuid>>& selectedComponents() const noexcept
    {
        return m_selectedComponents;
    }

    [[nodiscard]] SelectableComponentTreeView& componentTree() const noexcept { return *m_tree; }
    [[nodiscard]] QPushButton& confirmButton() const noexcept { return *m_confirmButton; }
    [[nodiscard]] QPushButton& cancelButton() const noexcept { return *m_cancelButton; }

private:
    SelectableComponentTreeView*     m_tree;
    QPushButton*                     m_confirmButton{nullptr};
    QPushButton*                     m_cancelButton{nullptr};
    std::optional<std::vector<Uuid>> m_selectedComponents;
};

}  // namespace QtRocket::Gui

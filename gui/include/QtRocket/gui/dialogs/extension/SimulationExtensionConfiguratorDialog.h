#pragma once

#include <memory>

#include <QDialog>
#include <QObject>
#include <QString>

#include "QtRocket/gui/configdialog/ConfigFields.h"

class QGridLayout;
class QLabel;
class QPushButton;
class QWidget;

namespace QtRocket
{
class SimulationExtension;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class BindingScope;
class DoubleBinding;
class IntBinding;
class IntSlider;
class IntSpinBox;
class SliderMapping;
class TextCommitter;

/// The dialog of a simulation extension's configurator (OpenRocket's
/// AbstractSwingSimulationExtensionConfigurator.configure(), swing simulation/extension/): a dialog
/// titled as its configurator says (the extension's name when it opens: the title stays while the
/// name changes with the configuration), modal for the whole application (Java:
/// APPLICATION_MODAL), resizable, at its preferred size, over its parent. It holds the
/// configuration panel (configurationPanel(), Java's sub-panel, MigLayout "fill, ins 0", in a
/// QGridLayout without margins, configurationGrid()), which the configurator fills
/// (AbstractSimulationExtensionConfigurator::buildConfigurationComponent()), and below it, after a
/// paragraph's gap, "Close" (button.close, objectName closeButton) on the right, the default
/// button. Close, Esc (Java: GUIUtil.installEscapeCloseOperation()) and the window's close button
/// close it.
///
/// The edits are live: the configurator binds its fields to the extension
/// (ObjectSelection::make<E>(extension, extension.changed()), kept by bindings()), and every edit
/// sets the extension's configuration at once; closing undoes nothing. The fields follow every
/// change of the extension (its setters emit changed()).
///
/// Closing (done(), whichever way): the fields' pending edits are committed first (the spin boxes'
/// typed text, the text fields': BindingScope::commitAll(); in Java a field commits when it loses
/// the focus, which the Close button takes), then the bindings are released (Java:
/// GUIUtil.setNullModels()), so that nothing the closing dialog's widgets do reaches the extension.
/// A dialog is closed once: it is made anew for every configuration.
///
/// The rows (Java's MigLayout cells): addNumberRow() and addCountRow() put a label in column 0, the
/// spin box in column 1, at its fixed width (Java: "w 65lp!"), a number's unit selector in column 2
/// (at least kUnitSelectorWidth wide: "w 25") and the slider after it, at its width ("w 75lp").
///
/// The extension is held by its std::shared_ptr while the dialog lives: the bindings' object
/// stays where they point.
///
/// Deviations from OpenRocket: a pending edit is committed however the dialog closes (Java's
/// fields commit on their focus loss only, which a click on Close gives them, but not the window's
/// close button: close() takes their models away before the hidden window's focus loss reaches
/// them; Esc in an edited spin box puts its value back first, in both programs); Enter in a spin
/// box leaves the dialog open (SpinBoxEditing; Java's spinner commits and then presses Close, the
/// default button); Qt places the dialog over its parent (Java: setLocationRelativeTo(owner)).
class SimulationExtensionConfiguratorDialog final : public QDialog
{
    Q_OBJECT

public:
    /// The spin boxes' width (Java: "w 65lp!").
    static constexpr int kSpinBoxWidth = 65;
    /// The least width of the unit selectors (Java: "w 25").
    static constexpr int kUnitSelectorWidth = 25;
    /// The sliders' width (Java: "w 75lp").
    static constexpr int kSliderWidth = 75;
    /// The gap between the configuration panel and Close (Java: "wrap para"), as the other dialogs
    /// take MigLayout's paragraph gap.
    static constexpr int kParagraphGap = 12;

    /// An empty dialog titled @p title over @p parent (null: none), configuring @p extension, not
    /// shown.
    /// @throws BugError when @p extension is null
    SimulationExtensionConfiguratorDialog(const QString&                       title,
                                          std::shared_ptr<SimulationExtension> extension,
                                          QWidget*                             parent);
    ~SimulationExtensionConfiguratorDialog() override;
    SimulationExtensionConfiguratorDialog(const SimulationExtensionConfiguratorDialog&) = delete;
    SimulationExtensionConfiguratorDialog& operator=(const SimulationExtensionConfiguratorDialog&) =
        delete;
    SimulationExtensionConfiguratorDialog(SimulationExtensionConfiguratorDialog&&) = delete;
    SimulationExtensionConfiguratorDialog& operator=(SimulationExtensionConfiguratorDialog&&) =
        delete;

    /// The extension the dialog configures.
    [[nodiscard]] const std::shared_ptr<SimulationExtension>& extension() const noexcept
    {
        return m_extension;
    }

    /// The configuration panel (Java's sub-panel), which the configurator fills, and its grid.
    [[nodiscard]] QWidget&     configurationPanel() const noexcept { return *m_panel; }
    [[nodiscard]] QGridLayout& configurationGrid() const noexcept { return *m_grid; }

    /// The dialog's bindings: the configurator keeps its selection of the extension and its
    /// bindings there; done() commits their fields and releases them.
    [[nodiscard]] BindingScope& bindings() const noexcept { return *m_bindings; }

    /// The committer of the panel's text fields (Java: a text field's focus listener): a
    /// configurator adds its text fields to it; done() commits them (BindingScope::commitAll()).
    [[nodiscard]] TextCommitter& textCommitter() const noexcept { return *m_textCommitter; }

    /// "Close".
    [[nodiscard]] QPushButton& closeButton() const noexcept { return *m_closeButton; }

    /// Adds a number row to @p row of the grid (Java: a JLabel, a JSpinner on the DoubleModel's
    /// spinner model with "w 65lp!", a UnitSelector with "w 25" and a BasicSlider on its slider
    /// model with "w 75lp"): the label @p label, the spin box, the unit selector and the slider
    /// under @p mapping of @p binding, each named @p property (ConfigFields::addNumberRow()).
    /// @throws BugError when @p binding is null
    ConfigFields::NumberWidgets addNumberRow(int row, const QString& label,
                                             const std::shared_ptr<DoubleBinding>& binding,
                                             const QString& property, const SliderMapping& mapping);

    /// The widgets of a count row.
    struct CountWidgets
    {
        QLabel*     label   = nullptr;
        IntSpinBox* spinBox = nullptr;
        IntSlider*  slider  = nullptr;
    };

    /// Adds a count row to @p row of the grid (Java: a JLabel, a JSpinner on the IntegerModel's
    /// spinner model with "w 65lp!", and a BasicSlider on its slider model with "w 75lp"): the
    /// label
    /// @p label in column 0, the IntSpinBox of @p binding in column 1, showing the locale's group
    /// separators as Java's spinner editor does ("5,000"), and its IntSlider over the binding's
    /// bounds in column 2, each named @p property.
    /// @throws BugError when @p binding is null
    CountWidgets addCountRow(int row, const QString& label,
                             const std::shared_ptr<IntBinding>& binding, const QString& property);

    /// Commits the fields' pending edits, releases the bindings, then closes the dialog
    /// (QDialog::done(); see the class comment).
    void done(int result) override;

private:
    std::shared_ptr<SimulationExtension> m_extension;
    QWidget*                             m_panel;
    QGridLayout*                         m_grid;
    std::unique_ptr<BindingScope>        m_bindings;
    TextCommitter*                       m_textCommitter;
    QPushButton*                         m_closeButton{nullptr};
};

}  // namespace QtRocket::Gui

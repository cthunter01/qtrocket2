#include "QtRocket/gui/dialogs/extension/SimulationExtensionConfiguratorDialog.h"

#include <memory>
#include <utility>

#include <QDialog>
#include <QGridLayout>
#include <QLabel>
#include <QPushButton>
#include <QString>
#include <QVBoxLayout>
#include <QWidget>
#include <Qt>

#include "QtRocket/gui/binding/DoubleBinding.h"
#include "QtRocket/gui/binding/IntBinding.h"
#include "QtRocket/gui/binding/SliderMapping.h"
#include "QtRocket/gui/configdialog/ConfigFields.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/widgets/BindingScope.h"
#include "QtRocket/gui/widgets/IntSlider.h"
#include "QtRocket/gui/widgets/IntSpinBox.h"
#include "QtRocket/gui/widgets/TextCommitter.h"
#include "QtRocket/gui/widgets/UnitSelector.h"
#include "QtRocket/gui/widgets/UnitSpinBox.h"
#include "QtRocket/gui/widgets/ValueSlider.h"
#include "QtRocket/simulation/extension/SimulationExtension.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

namespace
{

/// @p extension, which must not be null.
[[nodiscard]] std::shared_ptr<SimulationExtension> checkedExtension(
    std::shared_ptr<SimulationExtension> extension)
{
    if (extension == nullptr)
    {
        bug("A configurator's dialog needs the extension it configures");
    }
    return extension;
}

}  // namespace

SimulationExtensionConfiguratorDialog::SimulationExtensionConfiguratorDialog(
    const QString& title, std::shared_ptr<SimulationExtension> extension, QWidget* parent)
  : QDialog(parent),
    m_extension(checkedExtension(std::move(extension))),
    m_panel(makeChild<QWidget>(this)),
    m_grid(makeChild<QGridLayout>(m_panel)),
    m_bindings(std::make_unique<BindingScope>(*m_panel, nullptr)),
    m_textCommitter(makeChild<TextCommitter>(m_panel))
{
    // Java: the base's field "dialog", a JDialog of the parent window, modal for the application.
    setObjectName(QStringLiteral("dialog"));
    setWindowTitle(title);
    setWindowModality(Qt::ApplicationModal);

    // Java: the sub-panel (MigLayout "fill, ins 0") "grow, wrap para" in a panel (MigLayout
    // "fill"), then Close "right".
    m_panel->setObjectName(QStringLiteral("sub"));
    m_grid->setContentsMargins(0, 0, 0, 0);
    auto* const layout = makeChild<QVBoxLayout>(this);
    layout->addWidget(m_panel, 1);
    layout->addSpacing(kParagraphGap);
    //: button.close
    m_closeButton = makeChild<QPushButton>(this, tr("Close"));
    m_closeButton->setObjectName(QStringLiteral("closeButton"));
    // Java: GUIUtil.setDisposableDialogOptions(dialog, close) makes it the default button.
    m_closeButton->setDefault(true);
    layout->addWidget(m_closeButton, 0, Qt::AlignRight);
    connect(m_closeButton, &QPushButton::clicked, this, &QDialog::accept);
}

SimulationExtensionConfiguratorDialog::~SimulationExtensionConfiguratorDialog() = default;

ConfigFields::NumberWidgets SimulationExtensionConfiguratorDialog::addNumberRow(
    int row, const QString& label, const std::shared_ptr<DoubleBinding>& binding,
    const QString& property, const SliderMapping& mapping)
{
    ConfigFields::NumberWidgets widgets =
        ConfigFields::addNumberRow(*m_grid, row, label, binding, property, {.slider = mapping});
    widgets.spinBox->setFixedWidth(kSpinBoxWidth);
    widgets.unitSelector->setMinimumWidth(kUnitSelectorWidth);
    widgets.slider->setFixedWidth(kSliderWidth);
    return widgets;
}

SimulationExtensionConfiguratorDialog::CountWidgets
SimulationExtensionConfiguratorDialog::addCountRow(int row, const QString& label,
                                                   const std::shared_ptr<IntBinding>& binding,
                                                   const QString&                     property)
{
    if (binding == nullptr)
    {
        bug("A count row needs a binding");
    }
    CountWidgets widgets;
    widgets.label = makeChild<QLabel>(m_panel, label);
    m_grid->addWidget(widgets.label, row, 0);
    widgets.spinBox = makeChild<IntSpinBox>(m_panel, binding);
    widgets.spinBox->setObjectName(property);
    // Java's spinner editor formats the count with the locale's grouping ("5,000").
    widgets.spinBox->setGroupSeparatorShown(true);
    widgets.spinBox->setFixedWidth(kSpinBoxWidth);
    m_grid->addWidget(widgets.spinBox, row, 1);
    widgets.slider = makeChild<IntSlider>(m_panel, binding);
    widgets.slider->setObjectName(property);
    widgets.slider->setFixedWidth(kSliderWidth);
    m_grid->addWidget(widgets.slider, row, 2);
    return widgets;
}

void SimulationExtensionConfiguratorDialog::done(int result)
{
    // Java's close(): the fields' focus loss commits their edits, then GUIUtil.setNullModels()
    // takes the models off the widgets. A commit reports what it throws itself (BindingScope).
    m_bindings->commitAll();
    m_bindings->release();
    QDialog::done(result);
}

}  // namespace QtRocket::Gui

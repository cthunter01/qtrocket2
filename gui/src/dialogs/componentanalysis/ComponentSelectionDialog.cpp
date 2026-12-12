#include "QtRocket/gui/dialogs/componentanalysis/ComponentSelectionDialog.h"

#include <optional>
#include <vector>

#include <QDialog>
#include <QHBoxLayout>
#include <QObject>
#include <QPushButton>
#include <QString>
#include <QVBoxLayout>
#include <QWidget>

#include "QtRocket/gui/dialogs/ModalDialog.h"
#include "QtRocket/gui/tree/SelectableComponentTreeView.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket::Gui
{

ComponentSelectionDialog::ComponentSelectionDialog(OpenRocketDocument&      document,
                                                   const Preferences&       preferences,
                                                   const std::vector<Uuid>& offered,
                                                   const std::vector<Uuid>& initialSelection,
                                                   QWidget*                 parent)
  : QDialog(parent),
    m_tree(makeChild<SelectableComponentTreeView>(this, document, preferences, offered,
                                                  initialSelection))
{
    setObjectName(QStringLiteral("componentSelectionDialog"));
    //: Not translated in OpenRocket (ComponentSelectionDialog.java): the title of the component
    //: chooser
    setWindowTitle(tr("Select Components"));
    setModal(true);

    // Java: BorderLayout, the tree's scroll pane in the centre and a FlowLayout panel of the
    // buttons (centred) at the bottom.
    auto* layout = makeChild<QVBoxLayout>(this);
    layout->addWidget(m_tree, 1);

    auto* buttonPanel  = makeChild<QWidget>(this);
    auto* buttonLayout = makeChild<QHBoxLayout>(buttonPanel);
    buttonLayout->setContentsMargins(0, 0, 0, 0);
    buttonLayout->addStretch(1);
    //: ComponentSelectionDialog.btn.ConfirmSelection
    m_confirmButton = makeChild<QPushButton>(buttonPanel, tr("Confirm selection"));
    m_confirmButton->setObjectName(QStringLiteral("confirmButton"));
    m_confirmButton->setAutoDefault(false);
    buttonLayout->addWidget(m_confirmButton);
    //: button.cancel
    m_cancelButton = makeChild<QPushButton>(buttonPanel, tr("Cancel"));
    m_cancelButton->setObjectName(QStringLiteral("cancelButton"));
    m_cancelButton->setAutoDefault(false);
    buttonLayout->addWidget(m_cancelButton);
    buttonLayout->addStretch(1);
    layout->addWidget(buttonPanel);

    connect(m_confirmButton, &QPushButton::clicked, this, [this] {
        // updateSelectedComponents(): the selected paths' components, in their order.
        m_selectedComponents = m_tree->selectedComponentIds();
        accept();
    });
    connect(m_cancelButton, &QPushButton::clicked, this, [this] {
        m_selectedComponents.reset();
        reject();
    });

    // Java: setSize(400, 500).
    resize(kWidth, kHeight);
}

ComponentSelectionDialog::~ComponentSelectionDialog() = default;

std::optional<std::vector<Uuid>> ComponentSelectionDialog::choose(
    QWidget* parent, OpenRocketDocument& document, const Preferences& preferences,
    const std::vector<Uuid>& offered, const std::vector<Uuid>& initialSelection)
{
    ModalDialog<ComponentSelectionDialog> dialog(parent, document, preferences, offered,
                                                 initialSelection);
    const int                             result   = dialog.exec();
    const ComponentSelectionDialog* const answered = dialog.get();
    if (result != QDialog::Accepted || answered == nullptr)
    {
        return std::nullopt;
    }
    return answered->selectedComponents();
}

}  // namespace QtRocket::Gui

#include "QtRocket/gui/dialogs/customexpression/CustomExpressionDialog.h"

#include <QDialog>
#include <QPushButton>
#include <QString>
#include <QVBoxLayout>
#include <QWidget>
#include <Qt>

#include "QtRocket/gui/dialogs/customexpression/CustomExpressionPanel.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/MakeChild.h"

namespace QtRocket::Gui
{

CustomExpressionDialog::CustomExpressionDialog(OpenRocketDocument& document,
                                               const GuiServices& services, QWidget* parent)
  : QDialog(parent),
    m_document(&document),
    m_panel(makeChild<CustomExpressionPanel>(this, document, services))
{
    setObjectName(QStringLiteral("customExpressionDialog"));
    //: customExpressionPanel.lbl.CustomExpressions
    setWindowTitle(tr("Custom Expressions"));
    // JDialog(owner, title): modeless; DISPOSE_ON_CLOSE.
    setModal(false);
    setAttribute(Qt::WA_DeleteOnClose);

    // The content pane is the panel, which brings its own insets (MigLayout "fill").
    auto* layout = makeChild<QVBoxLayout>(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_panel);
    // Close: Java's parentDialog.dispose(); Escape (installEscapeCloseOperation()) is QDialog's.
    connect(&m_panel->closeButton(), &QPushButton::clicked, this, &QDialog::reject);

    // Java's pack().
    resize(sizeHint());
}

CustomExpressionDialog::~CustomExpressionDialog() = default;

}  // namespace QtRocket::Gui

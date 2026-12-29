#include "QtRocket/gui/dialogs/print/PrintDialog.h"

#include <initializer_list>
#include <optional>
#include <utility>
#include <vector>

#include <QCheckBox>
#include <QDialog>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPointer>
#include <QPushButton>
#include <QScopeGuard>
#include <QStackedWidget>
#include <QString>
#include <QVBoxLayout>
#include <QWidget>
#include <Qt>

#include "QtRocket/gui/dialogs/ModalDialog.h"
#include "QtRocket/gui/dialogs/print/PrintSettingsDialog.h"
#include "QtRocket/gui/dialogs/print/PrintTreeModel.h"
#include "QtRocket/gui/dialogs/print/PrintTreeView.h"
#include "QtRocket/gui/settings/PrintSettingsPreferences.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/MenuText.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/print/PaperSize.h"
#include "QtRocket/print/PrintSettings.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

namespace
{

/// The context of the dialog's guarded slots.
[[nodiscard]] QString context()
{
    return QStringLiteral("Print dialog");
}

}  // namespace

PrintDialog::PrintDialog(const Rocket& rocket, const GuiServices& services,
                         PaperSize defaultPaperSize, Handler handler, QWidget* parent)
  : QDialog(parent),
    m_services(services),
    m_defaultPaperSize(defaultPaperSize),
    m_handler(std::move(handler)),
    m_trees(makeChild<QStackedWidget>(this))
{
    QTROCKET_ASSERT(m_handler != nullptr);
    setObjectName(QStringLiteral("PrintDialog"));
    //: PrintDialog.title
    setWindowTitle(tr("Print or export"));
    // ModalityType.APPLICATION_MODAL.
    setWindowModality(Qt::ApplicationModal);

    const bool                               staged = rocket.getStageCount() > 1;
    const QString                            name   = QtStrings::fromUtf8(rocket.getName());
    const std::vector<PrintTreeModel::Stage> stages = PrintTreeModel::stagesOf(rocket);
    m_unstagedTree =
        addTree(PrintTreeModel::Shape::UNSTAGED, name, stages, QStringLiteral("noStagedTree"));
    m_stagedTree =
        staged ? addTree(PrintTreeModel::Shape::STAGED, name, stages, QStringLiteral("stagedTree"))
               : m_unstagedTree;

    // MigLayout("fill, gap rel unrel"): the gaps are the rows' own, and the tree takes what is
    // left of the height.
    auto* const column = makeChild<QVBoxLayout>(this);
    column->setSpacing(0);
    // "wrap unrel"
    //: PrintDialog.lbl.selectElements
    auto* const label = makeChild<QLabel>(this, tr("Select elements to include:"));
    label->setObjectName(QStringLiteral("selectElementsLabel"));
    column->addWidget(label);
    column->addSpacing(kUnrelatedGap);
    // "width 400lp, height 200lp, grow, wrap para"
    column->addWidget(m_trees, 1);
    column->addSpacing(kParagraphGap);
    // "pad 0, aligny top, split" ... "aligny top, wrap para"
    column->addWidget(makeOptions(staged));
    column->addSpacing(kParagraphGap);
    // "split, right, gap para"
    column->addWidget(makeButtons());

    // GUIUtil.setDisposableDialogOptions(this, previewButton): Preview is the default button and no
    // other button of the dialog may become it (a QDialog takes an auto-default button, which
    // every QPushButton in it is, when it is focused): Return presses Preview or, while that is
    // disabled, nothing.
    for (QPushButton* const button :
         std::initializer_list<QPushButton*>{m_settings, m_saveAsPdf, m_cancel})
    {
        button->setAutoDefault(false);
    }
    m_preview->setDefault(true);

    connectWidgets();
    showChosenTree();
    // pack(). resize(), as adjustSize() would cap the dialog at two thirds of the screen.
    resize(sizeHint());
}

PrintDialog::~PrintDialog() = default;

void PrintDialog::showDialog(const Rocket& rocket, const GuiServices& services,
                             PaperSize defaultPaperSize, Handler handler, QWidget& window)
{
    ModalDialog<PrintDialog> dialog(&window, rocket, services, defaultPaperSize,
                                    std::move(handler));
    dialog.exec();
}

PrintTreeModel& PrintDialog::shownModel() const
{
    return (m_byStage->isChecked() ? m_stagedTree : m_unstagedTree)->printModel();
}

PrintTreeView* PrintDialog::addTree(PrintTreeModel::Shape shape, const QString& rocketName,
                                    const std::vector<PrintTreeModel::Stage>& stages,
                                    const QString&                            objectName)
{
    auto* const model = makeChild<PrintTreeModel>(m_trees, shape, rocketName, stages);
    auto* const tree  = makeChild<PrintTreeView>(m_trees, *model);
    // The model outlives its view: a view's children go after the view's own destructor.
    model->setParent(tree);
    tree->setObjectName(objectName);
    m_trees->addWidget(tree);
    connect(model, &PrintTreeModel::ticksChanged, this,
            guarded([this] { renewOutputs(); }, context()));
    return tree;
}

QWidget* PrintDialog::makeOptions(bool staged)
{
    auto* const panel = makeChild<QWidget>(this);
    panel->setObjectName(QStringLiteral("optionsPanel"));
    // The boxes at the left, one below the other; Settings at the top right; between them the
    // column that grows (Java's empty panel, "growx").
    auto* const grid = makeChild<QGridLayout>(panel);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setHorizontalSpacing(kParagraphGap);
    grid->setVerticalSpacing(kRelatedGap);
    grid->setColumnStretch(1, 1);
    //: PrintDialog.checkbox.updateSimulations
    m_update = makeChild<QCheckBox>(panel, tr("Update simulation data"));
    m_update->setObjectName(QStringLiteral("updateSimulationsCheckbox"));
    m_update->setChecked(true);
    grid->addWidget(m_update, 0, 0);
    //: PrintDialog.checkbox.showByStage
    m_byStage = makeChild<QCheckBox>(panel, tr("Show by stage"));
    m_byStage->setObjectName(QStringLiteral("sortByStage"));
    m_byStage->setEnabled(staged);
    m_byStage->setChecked(staged);
    grid->addWidget(m_byStage, 1, 0);
    //: printdlg.but.settings
    m_settings = makeChild<QPushButton>(panel, tr("Settings"));
    m_settings->setObjectName(QStringLiteral("settingsButton"));
    grid->addWidget(m_settings, 0, 2, 2, 1, Qt::AlignTop);
    return panel;
}

QWidget* PrintDialog::makeButtons()
{
    // Plain buttons in Java's order: a QDialogButtonBox would order them as the platform does.
    auto* const panel = makeChild<QWidget>(this);
    panel->setObjectName(QStringLiteral("buttons"));
    auto* const row = makeChild<QHBoxLayout>(panel);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(kParagraphGap);
    row->addStretch(1);
    // Escaped: Qt would take the ampersand for a mnemonic's mark.
    //: PrintDialog.but.previewAndPrint
    m_preview = makeChild<QPushButton>(panel, MenuText::escaped(tr("Preview & Print")));
    m_preview->setObjectName(QStringLiteral("previewButton"));
    row->addWidget(m_preview);
    //: printdlg.but.saveaspdf
    m_saveAsPdf = makeChild<QPushButton>(panel, tr("Save as PDF"));
    m_saveAsPdf->setObjectName(QStringLiteral("saveAsPDF"));
    row->addWidget(m_saveAsPdf);
    //: button.cancel
    m_cancel = makeChild<QPushButton>(panel, tr("Cancel"));
    m_cancel->setObjectName(QStringLiteral("cancel"));
    row->addWidget(m_cancel);
    return panel;
}

void PrintDialog::connectWidgets()
{
    connect(m_byStage, &QCheckBox::toggled, this, guarded([this] { showChosenTree(); }, context()));
    connect(m_settings, &QPushButton::clicked, this,
            guarded([this] { editSettings(); }, context()));
    connect(m_preview, &QPushButton::clicked, this,
            guarded([this] { requestOutput(Output::PREVIEW); }, context()));
    connect(m_saveAsPdf, &QPushButton::clicked, this,
            guarded([this] { requestOutput(Output::PDF_FILE); }, context()));
    connect(m_cancel, &QPushButton::clicked, this, &QDialog::reject);
}

void PrintDialog::showChosenTree()
{
    m_trees->setCurrentWidget(m_byStage->isChecked() ? m_stagedTree : m_unstagedTree);
    // OpenRocket bug 251: the other tree may have a tick where this one has none.
    renewOutputs();
}

void PrintDialog::renewOutputs()
{
    const bool anything = shownModel().anyTicked();
    m_preview->setEnabled(anything);
    m_saveAsPdf->setEnabled(anything);
}

void PrintDialog::editSettings()
{
    const std::optional<PrintSettings> edited = PrintSettingsDialog::edit(
        this, PrintSettingsPreferences::load(m_services.preferences(), m_defaultPaperSize),
        m_defaultPaperSize, m_services.prompts());
    // None: this dialog went with the settings dialog over it.
    if (edited.has_value())
    {
        PrintSettingsPreferences::store(m_services.preferences(), *edited);
    }
}

void PrintDialog::requestOutput(Output output)
{
    if (m_requesting)
    {
        return;
    }
    // Copies: the handler's event loops may destroy this dialog, m_handler with it, while the
    // handler still reads its captures and the request.
    const Handler handler = m_handler;
    const Request request{
        .output    = output,
        .selection = shownModel().selection(),
        .settings  = PrintSettingsPreferences::load(m_services.preferences(), m_defaultPaperSize),
        .updateSimulations = m_update->isChecked()};
    const QPointer<PrintDialog> self(this);
    m_requesting    = true;
    const auto over = qScopeGuard([&self] {
        // Not through self->: GCC's -Wnull-dereference reports QPointer's operator.
        if (PrintDialog* const dialog = self.data(); dialog != nullptr)
        {
            dialog->m_requesting = false;
        }
    });
    if (handler(*this, request) && !self.isNull())
    {
        accept();
    }
}

}  // namespace QtRocket::Gui

#include "QtRocket/gui/dialogs/print/MonteCarloReportOptionsDialog.h"

#include <algorithm>
#include <functional>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include <QAbstractItemView>
#include <QDialogButtonBox>
#include <QEvent>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QModelIndex>
#include <QModelIndexList>
#include <QMouseEvent>
#include <QObject>
#include <QPersistentModelIndex>
#include <QPointer>
#include <QPushButton>
#include <QScopeGuard>
#include <QSize>
#include <QString>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>
#include <Qt>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/dialogs/ModalDialog.h"
#include "QtRocket/gui/dialogs/OptionDialog.h"
#include "QtRocket/gui/dialogs/print/MonteCarloReportTableModel.h"
#include "QtRocket/gui/dialogs/simulation/MonteCarloTableView.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/SimulationDialogs.h"
#include "QtRocket/gui/widgets/HeaderToolTipTable.h"
#include "QtRocket/gui/widgets/PressedIndex.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

namespace
{

using Model = MonteCarloReportTableModel;

/// The context of the dialog's guarded slots.
[[nodiscard]] QString context()
{
    return QStringLiteral("Monte Carlo report simulations");
}

/// The question's panel, with Java's preferred size.
class OptionsPanel final : public QWidget
{
public:
    using QWidget::QWidget;

    [[nodiscard]] QSize sizeHint() const override
    {
        return MonteCarloReportOptionsDialog::kPanelSize;
    }
};

/// @p request, when it names what the dialog needs.
[[nodiscard]] MonteCarloReportOptionsDialog::Request checked(
    MonteCarloReportOptionsDialog::Request request)
{
    QTROCKET_ASSERT(request.document != nullptr);
    QTROCKET_ASSERT(request.window != nullptr);
    QTROCKET_ASSERT(request.cache != nullptr);
    return request;
}

}  // namespace

MonteCarloReportOptionsDialog::MonteCarloReportOptionsDialog(const GuiServices& services,
                                                             Request request, QWidget* parent)
  : OptionDialog(MessageType::PLAIN,
                 //: printdlg.monteCarlo.title
                 tr("Monte Carlo report simulations"), parent),
    m_services(services),
    m_request(checked(std::move(request))),
    m_model(makeChild<Model>(this, m_request.document->getSimulations(), *m_request.cache,
                             services.preferences())),
    // JOptionPane.OK_CANCEL_OPTION.
    m_ok(addOption(QDialogButtonBox::Ok)),
    m_cancel(addOption(QDialogButtonBox::Cancel))
{
    setObjectName(QStringLiteral("MonteCarloReportOptionsDialog"));
    // The BorderLayout(0, 4) in an empty border of 4: the table, and the button at the right below.
    auto* const panel = makeChild<OptionsPanel>(messageArea());
    panel->setObjectName(QStringLiteral("optionsPanel"));
    auto* const column = makeChild<QVBoxLayout>(panel);
    column->setContentsMargins(kMargin, kMargin, kMargin, kMargin);
    column->setSpacing(kMargin);
    makeTable(*panel);
    column->addWidget(m_table, 1);
    auto* const controls = makeChild<QWidget>(panel);
    controls->setObjectName(QStringLiteral("controls"));
    auto* const buttonRow = makeChild<QHBoxLayout>(controls);
    buttonRow->setContentsMargins(0, 0, 0, 0);
    buttonRow->addStretch(1);
    //: printdlg.monteCarlo.configure
    m_configure = makeChild<QPushButton>(controls, tr("Configure\u2026"));
    m_configure->setObjectName(QStringLiteral("configureButton"));
    // OK is the default button, also while this one has the focus.
    m_configure->setAutoDefault(false);
    buttonRow->addWidget(m_configure);
    column->addWidget(controls);
    addMessageWidget(panel);

    connect(m_model, &Model::configurationRequested, this,
            guarded([this](int row) { requestConfiguration(row); }, context()));
    connect(m_table->selectionModel(), &QItemSelectionModel::selectionChanged, this,
            guarded([this] { updateConfigureButton(); }, context()));
    // configureSelectedSimulation().
    connect(m_configure, &QPushButton::clicked, this,
            guarded(
                [this] {
                    const QModelIndexList rows = m_table->selectionModel()->selectedRows();
                    if (!rows.isEmpty())
                    {
                        requestConfiguration(rows.constFirst().row());
                    }
                },
                context()));
    updateConfigureButton();
    setInitialOption(m_ok);
    // pack(). resize(), as adjustSize() would cap the dialog at two thirds of the screen.
    resize(sizeHint());
}

MonteCarloReportOptionsDialog::~MonteCarloReportOptionsDialog() = default;

std::optional<std::vector<std::shared_ptr<Simulation>>> MonteCarloReportOptionsDialog::ask(
    QWidget* parent, const GuiServices& services, const Request& request)
{
    // Java's showDialog() refreshes the statuses first; a new dialog reads them as it paints.
    ModalDialog<MonteCarloReportOptionsDialog> dialog(parent, services, request);
    dialog.exec();
    const MonteCarloReportOptionsDialog* const question = dialog.get();
    if (question == nullptr || !question->isOk())
    {
        return std::nullopt;
    }
    return question->model().selectedSimulations();
}

bool MonteCarloReportOptionsDialog::isOk() const noexcept
{
    return chosenOption() == m_ok;
}

void MonteCarloReportOptionsDialog::makeTable(QWidget& panel)
{
    // A plain JTable: its header without tool tips, no row header, no editor but the check box.
    m_table =
        makeChild<MonteCarloTableView>(&panel, m_model, HeaderToolTipTable::ToolTipProvider());
    m_table->setObjectName(QStringLiteral("table"));
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->verticalHeader()->hide();
    QHeaderView* const header = m_table->horizontalHeader();
    header->setMinimumSectionSize(std::min(header->minimumSectionSize(), kIncludeColumnWidth));
    header->setSectionResizeMode(Model::kIncludeColumn, QHeaderView::Fixed);
    header->setSectionResizeMode(Model::kSimulationColumn, QHeaderView::Stretch);
    header->resizeSection(Model::kIncludeColumn, kIncludeColumnWidth);
    header->resizeSection(Model::kConfigurationColumn, kConfigurationColumnWidth + kColumnShare);
    header->resizeSection(Model::kRunsColumn, kRunsColumnWidth + kColumnShare);
    header->resizeSection(Model::kStatusColumn, kStatusColumnWidth + kColumnShare);
    m_table->viewport()->installEventFilter(this);
}

void MonteCarloReportOptionsDialog::updateConfigureButton()
{
    m_configure->setEnabled(m_table->selectionModel()->hasSelection());
}

bool MonteCarloReportOptionsDialog::eventFilter(QObject* watched, QEvent* event)
{
    const auto* const mouse = dynamic_cast<const QMouseEvent*>(event);
    if (watched != m_table->viewport() || mouse == nullptr)
    {
        return OptionDialog::eventFilter(watched, event);
    }
    const QModelIndex index = m_table->indexAt(mouse->position().toPoint());
    switch (event->type())
    {
        case QEvent::MouseButtonPress:
        case QEvent::MouseButtonDblClick:
            if (mouse->button() == Qt::LeftButton)
            {
                press(index);
            }
            // The view takes the focus and the row's selection from it.
            return false;
        case QEvent::MouseMove:
            // Java's check box takes the drags that begin on it; the view would select the rows
            // they pass.
            return m_pressed.isValid() && mouse->buttons().testFlag(Qt::LeftButton);
        case QEvent::MouseButtonRelease:
            return mouse->button() == Qt::LeftButton && release(index);
        default:
            return OptionDialog::eventFilter(watched, event);
    }
}

void MonteCarloReportOptionsDialog::press(const QModelIndex& index)
{
    m_pressed = QPersistentModelIndex();
    if (index.isValid() && index.column() == Model::kIncludeColumn)
    {
        m_pressed = index;
        // The view selects nothing for a press on the box itself.
        makePressedIndexCurrent(*m_table, index);
    }
}

bool MonteCarloReportOptionsDialog::release(const QModelIndex& index)
{
    if (!m_pressed.isValid())
    {
        return false;
    }
    const bool click = QModelIndex(m_pressed) == index;
    m_pressed        = QPersistentModelIndex();
    if (click)
    {
        Guard::run(
            [this, &index] {
                const bool ticked = m_model->data(index, Qt::CheckStateRole).toInt() ==
                                    static_cast<int>(Qt::Checked);
                m_model->setData(index, static_cast<int>(ticked ? Qt::Unchecked : Qt::Checked),
                                 Qt::CheckStateRole);
            },
            context());
    }
    // The view would toggle the box again, or select the row the mouse was dragged to.
    return true;
}

void MonteCarloReportOptionsDialog::requestConfiguration(int row)
{
    if (m_configuring)
    {
        return;
    }
    m_configuring = true;
    QTimer::singleShot(
        0, this,
        guarded([this, simulation = m_model->simulationAt(row)] { configure(simulation); },
                context()));
}

void MonteCarloReportOptionsDialog::configure(const std::shared_ptr<Simulation>& simulation)
{
    const QPointer<MonteCarloReportOptionsDialog> self(this);
    auto                                          notShown = qScopeGuard([&self] {
        // Not through self->: GCC's -Wnull-dereference reports QPointer's operator.
        if (MonteCarloReportOptionsDialog* const dialog = self.data(); dialog != nullptr)
        {
            dialog->m_configuring = false;
        }
    });
    // Closed in the turn between the request and this one: no dialog over a question answered.
    if (SimulationDialogs* const dialogs = m_services.simulationDialogs();
        dialogs != nullptr && isVisible())
    {
        dialogs->showLandingDispersion(m_request.window,
                                       {.document            = m_request.document,
                                        .simulation          = simulation,
                                        .cache               = m_request.cache,
                                        .pauseBackgroundRuns = setupPauseOf(simulation)});
        notShown.dismiss();
    }
}

std::function<void(bool)> MonteCarloReportOptionsDialog::setupPauseOf(
    const std::shared_ptr<Simulation>& simulation)
{
    const QPointer<MonteCarloReportOptionsDialog> self(this);
    std::function<void()>                         closed = [self, simulation] {
        if (MonteCarloReportOptionsDialog* const dialog = self.data(); dialog != nullptr)
        {
            dialog->configured(*simulation);
        }
    };
    return [closed = std::move(closed), windowPause = m_request.pauseBackgroundRuns](bool paused) {
        // Copies: what the window's pause runs may end the setup dialog, this function with it, and
        // the question.
        const std::function<void()>     afterwards = closed;
        const std::function<void(bool)> pause      = windowPause;
        // Also when the window's pause throws: else the question would take its setup dialog for
        // open, and refuse the next one, until it is closed. Guarded, as that exception is then
        // under way.
        const auto over = qScopeGuard([&afterwards, paused] {
            if (!paused)
            {
                Guard::run(afterwards, context());
            }
        });
        if (pause)
        {
            pause(paused);
        }
    };
}

void MonteCarloReportOptionsDialog::configured(const Simulation& simulation)
{
    m_configuring = false;
    m_model->configurationChanged(simulation);
}

}  // namespace QtRocket::Gui

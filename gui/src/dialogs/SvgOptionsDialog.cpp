#include "QtRocket/gui/dialogs/SvgOptionsDialog.h"

#include <algorithm>
#include <initializer_list>
#include <optional>
#include <vector>

#include <QDialog>
#include <QHBoxLayout>
#include <QLayout>
#include <QList>
#include <QPushButton>
#include <QSize>
#include <QSplitter>
#include <QString>
#include <QStringList>
#include <QTabWidget>
#include <QVBoxLayout>
#include <QWidget>
#include <Qt>

#include "QtRocket/file/svg/SvgExportOptions.h"
#include "QtRocket/gui/dialogs/ModalDialog.h"
#include "QtRocket/gui/dialogs/SvgOptionPanel.h"
#include "QtRocket/gui/tree/SelectableComponentTreeView.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket::Gui
{

namespace
{

/// The context of the dialog's guarded slots.
[[nodiscard]] QString context()
{
    return QStringLiteral("SVG options dialog");
}

/// Makes @p button a plain button that Return does not press (the dialog has no default button).
void makePlain(QPushButton& button)
{
    button.setAutoDefault(false);
    button.setDefault(false);
}

/// The components @p request offers; a request names its design and its preferences.
[[nodiscard]] std::vector<Uuid> offeredBy(const UserPrompts::SvgExportOptionsRequest& request)
{
    QTROCKET_ASSERT(request.document != nullptr);
    QTROCKET_ASSERT(request.preferences != nullptr);
    return request.offered;
}

}  // namespace

SvgOptionsDialog::SvgOptionsDialog(const UserPrompts::SvgExportOptionsRequest& request,
                                   UserPrompts& prompts, QWidget* parent)
  : QDialog(parent), m_prompts(&prompts), m_offered(offeredBy(request))
{
    setObjectName(QStringLiteral("SvgOptionsDialog"));
    // OpenRocket bug (to be numbered): SvgOptionsDialog's title and buttons are hard-coded
    // English; no Escape. The title is tr() here, as the two buttons' texts in makeButtons(), and
    // QDialog's Escape is left as it is: it closes the dialog as the close button does.
    //: Hard-coded English in OpenRocket (SvgOptionsDialog): the dialog's title
    setWindowTitle(tr("SVG Export Options"));
    // super(owner, "SVG Export Options", true): modal.
    setWindowModality(Qt::ApplicationModal);

    // The content pane's BorderLayout: the split pane (CENTER) over the buttons (SOUTH).
    auto* const content = makeChild<QVBoxLayout>(this);
    content->setContentsMargins(0, 0, 0, 0);
    content->setSpacing(0);

    content->addWidget(makeSplitPane(request, prompts), 1);
    content->addWidget(makeButtons());

    connect(m_selectAll, &QPushButton::clicked, this,
            guarded([this] { selectAllComponents(); }, context()));
    connect(m_selectNone, &QPushButton::clicked, this,
            guarded([this] { selectNoneComponents(); }, context()));
    connect(m_ok, &QPushButton::clicked, this, guarded([this] { confirm(); }, context()));
    // Cancel: confirmed = false; dispose().
    connect(m_cancel, &QPushButton::clicked, this, &QDialog::reject);

    packAndPlaceDivider();
}

SvgOptionsDialog::~SvgOptionsDialog() = default;

std::optional<UserPrompts::SvgExportChoice> SvgOptionsDialog::ask(
    QWidget* parent, const UserPrompts::SvgExportOptionsRequest& request, UserPrompts& prompts)
{
    ModalDialog<SvgOptionsDialog> dialog(parent, request, prompts);
    dialog.exec();
    const SvgOptionsDialog* const answered = dialog.get();
    if (answered == nullptr || !answered->isConfirmed())
    {
        return std::nullopt;
    }
    return UserPrompts::SvgExportChoice{.options      = answered->exportOptions(),
                                        .componentIds = answered->selectedComponentIds()};
}

SvgExportOptions SvgOptionsDialog::exportOptions() const
{
    return m_panel->options();
}

std::vector<Uuid> SvgOptionsDialog::selectedComponentIds() const
{
    return m_tree->selectedComponentIds();
}

UserPrompts::Message SvgOptionsDialog::noSelectionMessage()
{
    return {.severity = UserPrompts::Severity::WARNING,
            //: SVGOptionPanel.noSelection.title
            .title = tr("No Components Selected"),
            //: SVGOptionPanel.noSelection.message
            .lines = QStringList{tr("Please select at least one component to export.")}};
}

QWidget* SvgOptionsDialog::makeSplitPane(const UserPrompts::SvgExportOptionsRequest& request,
                                         UserPrompts&                                prompts)
{
    // JSplitPane(HORIZONTAL_SPLIT, optionsPanel, tabbedPane).
    m_splitPane = makeChild<QSplitter>(this, Qt::Horizontal);
    m_splitPane->setObjectName(QStringLiteral("splitPane"));
    m_splitPane->setChildrenCollapsible(false);
    m_panel = makeChild<SvgOptionPanel>(m_splitPane, request.options, prompts);
    m_panel->setObjectName(QStringLiteral("optionsPanel"));
    m_splitPane->addWidget(m_panel);
    m_tabbedPane = makeChild<QTabWidget>(m_splitPane);
    m_tabbedPane->setObjectName(QStringLiteral("tabbedPane"));
    //: SVGOptionPanel.tab.components
    m_tabbedPane->addTab(makeComponentsTab(request), tr("Components"));
    m_splitPane->addWidget(m_tabbedPane);
    // setResizeWeight(0.4): both sides stretch (the class comment's deviation: a QSplitter
    // shares a change of its width in proportion to the sides' widths).
    m_splitPane->setStretchFactor(0, kPanelShare);
    m_splitPane->setStretchFactor(1, kTabsShare);
    return m_splitPane;
}

QWidget* SvgOptionsDialog::makeComponentsTab(const UserPrompts::SvgExportOptionsRequest& request)
{
    // componentsTabPanel: BorderLayout, the tree's scroll pane (CENTER) inside an empty border of
    // 10 pixels at its right, over the buttons' panel (SOUTH).
    auto* const tab = makeChild<QWidget>(m_tabbedPane);
    tab->setObjectName(QStringLiteral("componentsTabPanel"));
    auto* const layout = makeChild<QVBoxLayout>(tab);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    auto* const treePanel = makeChild<QWidget>(tab);
    treePanel->setObjectName(QStringLiteral("treeScrollPane"));
    auto* const treeLayout = makeChild<QHBoxLayout>(treePanel);
    treeLayout->setContentsMargins(0, 0, kTreeGap, 0);
    // The components offered, and of the initial selection those that are offered
    // (SvgOptionsDialog.java:57-65; the view leaves the others out).
    m_tree =
        makeChild<SelectableComponentTreeView>(treePanel, *request.document, *request.preferences,
                                               request.offered, request.initialSelection);
    m_tree->setObjectName(QStringLiteral("componentTree"));
    treeLayout->addWidget(m_tree);
    layout->addWidget(treePanel, 1);

    // FlowLayout(FlowLayout.LEFT): the two buttons at the left, 5 pixels around and between.
    auto* const buttonPanel = makeChild<QWidget>(tab);
    buttonPanel->setObjectName(QStringLiteral("buttonPanel"));
    auto* const buttons = makeChild<QHBoxLayout>(buttonPanel);
    buttons->setContentsMargins(kButtonGap, kButtonGap, kButtonGap, kButtonGap);
    buttons->setSpacing(kButtonGap);
    //: SVGOptionPanel.btn.selectAll
    m_selectAll = makeChild<QPushButton>(buttonPanel, tr("Select All"));
    m_selectAll->setObjectName(QStringLiteral("selectAllButton"));
    //: SVGOptionPanel.btn.selectNone
    m_selectNone = makeChild<QPushButton>(buttonPanel, tr("Select None"));
    m_selectNone->setObjectName(QStringLiteral("selectNoneButton"));
    for (QPushButton* const button : {m_selectAll, m_selectNone})
    {
        makePlain(*button);
        buttons->addWidget(button);
    }
    buttons->addStretch(1);
    layout->addWidget(buttonPanel);
    return tab;
}

QWidget* SvgOptionsDialog::makeButtons()
{
    // FlowLayout(FlowLayout.RIGHT): Cancel, then OK, at the right. Plain buttons: a button box
    // would make OK the default button when the dialog is shown, and Java's dialog has none.
    auto* const panel = makeChild<QWidget>(this);
    panel->setObjectName(QStringLiteral("buttons"));
    auto* const row = makeChild<QHBoxLayout>(panel);
    row->setContentsMargins(kButtonGap, kButtonGap, kButtonGap, kButtonGap);
    row->setSpacing(kButtonGap);
    row->addStretch(1);
    //: Hard-coded English in OpenRocket (SvgOptionsDialog): the button "Cancel"
    m_cancel = makeChild<QPushButton>(panel, tr("Cancel"));
    m_cancel->setObjectName(QStringLiteral("cancel"));
    //: Hard-coded English in OpenRocket (SvgOptionsDialog): the button "OK"
    m_ok = makeChild<QPushButton>(panel, tr("OK"));
    m_ok->setObjectName(QStringLiteral("ok"));
    for (QPushButton* const button : {m_cancel, m_ok})
    {
        makePlain(*button);
        row->addWidget(button);
    }
    return panel;
}

void SvgOptionsDialog::packAndPlaceDivider()
{
    // pack(), then setSize(Math.max(600, getWidth()), getHeight()). resize(), as adjustSize()
    // would cap the dialog at two thirds of the screen.
    const QSize packed = sizeHint();
    resize(std::max(kMinimumWidth, packed.width()), packed.height());
    // setDividerLocation(300): the options' width, the tabs taking the rest. The split has its
    // width once the dialog's layout has run.
    layout()->activate();
    const int rest = m_splitPane->width() - m_splitPane->handleWidth() - kDividerLocation;
    m_splitPane->setSizes(QList<int>{kDividerLocation, std::max(rest, 0)});
}

void SvgOptionsDialog::selectAllComponents()
{
    // setSelectionPaths(makeTreePaths(exportableComponents)): the Rocket's row too.
    m_tree->setSelectedComponentIds(m_offered);
}

void SvgOptionsDialog::selectNoneComponents()
{
    // getSelectionModel().clearSelection().
    m_tree->setSelectedComponentIds({});
}

void SvgOptionsDialog::confirm()
{
    // Java's OK takes the focus, which commits the spinner being edited.
    static_cast<void>(m_panel->commitEdits());
    if (m_tree->selectedComponentIds().empty())
    {
        // The message's event loop may take the dialog with its parent: nothing after it.
        m_prompts->showMessage(this, noSelectionMessage());
        return;
    }
    m_confirmed = true;
    accept();
}

}  // namespace QtRocket::Gui

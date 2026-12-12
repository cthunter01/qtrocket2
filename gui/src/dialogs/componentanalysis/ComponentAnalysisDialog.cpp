#include "QtRocket/gui/dialogs/componentanalysis/ComponentAnalysisDialog.h"

#include <optional>

#include <QCloseEvent>
#include <QDialog>
#include <QHBoxLayout>
#include <QObject>
#include <QPushButton>
#include <QString>
#include <QTabWidget>
#include <QVBoxLayout>
#include <QWidget>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/dialogs/componentanalysis/ComponentAnalysisGeneralPanel.h"
#include "QtRocket/gui/figure/RocketPanel.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

namespace
{

/// The context of the dialog's reports (Guard).
[[nodiscard]] QString context()
{
    return QStringLiteral("Component analysis");
}

}  // namespace

ComponentAnalysisDialog::ComponentAnalysisDialog(OpenRocketDocument&            document,
                                                 RocketPanel&                   rocketPanel,
                                                 const GuiServices&             services,
                                                 const std::optional<Settings>& initialSettings,
                                                 QWidget*                       parent)
  : QDialog(parent),
    m_document(&document),
    m_rocketPanel(&rocketPanel),
    m_services(services),
    m_tabs(makeChild<QTabWidget>(this))
{
    if (&rocketPanel.document() != &document)
    {
        bug("The component analysis dialog's design view shows another document");
    }
    setObjectName(QStringLiteral("componentAnalysisDialog"));
    //: ComponentAnalysisDialog.componentanalysis
    setWindowTitle(tr("Component analysis"));
    setModal(false);

    // Java: MigLayout("fill, hidemode 3"): the tabs, then the buttons at the bottom right.
    auto* content = makeChild<QVBoxLayout>(this);
    m_tabs->setObjectName(QStringLiteral("tabbedPane"));
    m_general = makeChild<ComponentAnalysisGeneralPanel>(
        m_tabs, rocketPanel, m_services,
        initialSettings.has_value() ? std::optional(initialSettings->general) : std::nullopt);
    //: ComponentAnalysisDialog.tab.General
    m_tabs->addTab(m_general, tr("General"));
    m_plotExport = makePlotExportTab();
    //: ComponentAnalysisDialog.tab.PlotExport
    const int plotExportIndex = m_tabs->addTab(m_plotExport, tr("Plot / Export"));
    if (initialSettings.has_value() && initialSettings->selectedTab >= 0 &&
        initialSettings->selectedTab < m_tabs->count())
    {
        m_tabs->setCurrentIndex(initialSettings->selectedTab);
    }
    content->addWidget(m_tabs, 1);

    // "Close" and the OK button on the right ("gapbefore push, split 2, right"), neither the
    // default button.
    auto* buttonRow = makeChild<QWidget>(this);
    m_buttons       = makeChild<QHBoxLayout>(buttonRow);
    m_buttons->setContentsMargins(0, 0, 0, 0);
    m_buttons->addStretch(1);
    //: dlg.but.close
    m_closeButton = makeChild<QPushButton>(buttonRow, tr("Close"));
    m_closeButton->setObjectName(QStringLiteral("closeButton"));
    m_closeButton->setAutoDefault(false);
    m_buttons->addWidget(m_closeButton);
    // The Plot / Export tab's OK button (Java: plotExportTab.getOkButton(), "tag cancel"), when the
    // tab has one (makePlotExportTab() sets it); shown while that tab is selected.
    if (m_okButton != nullptr)
    {
        m_okButton->setParent(buttonRow);
        m_okButton->setAutoDefault(false);
        m_buttons->addWidget(m_okButton);
    }
    content->addWidget(buttonRow);
    connect(m_closeButton, &QPushButton::clicked, this, &QDialog::reject);

    connect(m_tabs, &QTabWidget::currentChanged, this,
            guarded([this, plotExportIndex](int index) { showOkButton(index == plotExportIndex); },
                    context()));
    showOkButton(m_tabs->currentIndex() == plotExportIndex);

    // Java's pack().
    resize(sizeHint());
}

ComponentAnalysisDialog::~ComponentAnalysisDialog() = default;

QWidget* ComponentAnalysisDialog::makePlotExportTab()
{
    // The Plot / Export tab (Java's ComponentAnalysisPlotExportPanel over the General tab's
    // parameters, calculator and rocket, which gives the dialog its OK button: m_okButton): an
    // empty page until it is built.
    auto* page = makeChild<QWidget>(m_tabs);
    page->setObjectName(QStringLiteral("plotExportTab"));
    return page;
}

void ComponentAnalysisDialog::showOkButton(bool visible)
{
    if (m_okButton != nullptr)
    {
        m_okButton->setVisible(visible);
    }
}

ComponentAnalysisDialog::Settings ComponentAnalysisDialog::captureSettings() const
{
    return Settings{.selectedTab = m_tabs->currentIndex(), .general = m_general->settings()};
}

ComponentAnalysisDialog::Settings ComponentAnalysisDialog::settings() const
{
    if (m_closedSettings.has_value())
    {
        return *m_closedSettings;
    }
    return captureSettings();
}

void ComponentAnalysisDialog::end()
{
    if (m_closed)
    {
        return;
    }
    // Java's windowClosed listeners: the General tab's first (it keeps its settings and lets go
    // of the parameters' and the rocket's listeners), then the dialog's.
    m_closed = true;
    m_general->stop();
    m_closedSettings = captureSettings();
}

void ComponentAnalysisDialog::done(int result)
{
    end();
    QDialog::done(result);
}

void ComponentAnalysisDialog::closeEvent(QCloseEvent* event)
{
    QDialog::closeEvent(event);
    if (event->isAccepted())
    {
        end();
    }
}

}  // namespace QtRocket::Gui

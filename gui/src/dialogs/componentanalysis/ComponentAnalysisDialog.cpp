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
#include "QtRocket/gui/dialogs/componentanalysis/ComponentAnalysisPlotExportPanel.h"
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
  : ComponentAnalysisDialog(document, rocketPanel, services, initialSettings,
                            ComponentAnalysisPlotExportPanel::Ranges(), parent)
{
}

ComponentAnalysisDialog::ComponentAnalysisDialog(
    OpenRocketDocument& document, RocketPanel& rocketPanel, const GuiServices& services,
    const std::optional<Settings>&                  initialSettings,
    const ComponentAnalysisPlotExportPanel::Ranges& ranges, QWidget* parent)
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
    m_plotExport = makePlotExportTab(initialSettings, ranges);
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

RocketPanel* ComponentAnalysisDialog::rocketPanel() const noexcept
{
    // Out of line: QPointer::data() needs the complete RocketPanel, which the header does not
    // include (its users, such as app/ApplicationSession.h through main/ComponentAnalysisRequests,
    // need not).
    return m_rocketPanel.data();
}

ComponentAnalysisPlotExportPanel* ComponentAnalysisDialog::makePlotExportTab(
    const std::optional<Settings>&                  initialSettings,
    const ComponentAnalysisPlotExportPanel::Ranges& ranges)
{
    // Java's ComponentAnalysisPlotExportPanel over the General tab's parameters, calculator and
    // rocket, which gives the dialog its OK button.
    auto* panel = makeChild<ComponentAnalysisPlotExportPanel>(
        m_tabs, *m_document, m_general->parameters(), m_general->aerodynamicCalculator(),
        m_general->rocket(), m_services,
        initialSettings.has_value() ? std::optional(initialSettings->plotExport) : std::nullopt,
        ranges);
    m_okButton = &panel->okButton();
    return panel;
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
    return Settings{.selectedTab = m_tabs->currentIndex(),
                    .general     = m_general->settings(),
                    .plotExport  = m_plotExport->settings()};
}

ComponentAnalysisPlotExportPanel::Ranges ComponentAnalysisDialog::ranges() const
{
    if (m_closedRanges.has_value())
    {
        return *m_closedRanges;
    }
    return m_plotExport->ranges();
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
    m_closedRanges   = m_plotExport->ranges();
    if (m_retainSettingsOnClose)
    {
        // The Plot / Export tab's getSettings(): the export's CSV options and ticks stored.
        m_plotExport->storePreferences();
    }
}

void ComponentAnalysisDialog::done(int result)
{
    // Inside an event handler (Close, Escape, the window's close): a BugError is reported, and the
    // dialog closes all the same.
    Guard::run([this] { end(); }, context());
    QDialog::done(result);
}

void ComponentAnalysisDialog::closeEvent(QCloseEvent* event)
{
    QDialog::closeEvent(event);
    if (event->isAccepted())
    {
        Guard::run([this] { end(); }, context());
    }
}

}  // namespace QtRocket::Gui

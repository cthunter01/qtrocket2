#include "QtRocket/gui/dialogs/componentanalysis/CAPlotDialog.h"

#include <utility>

#include <QDialog>
#include <QObject>
#include <QString>
#include <QWidget>

#include "QtRocket/componentanalysis/CADataBranch.h"
#include "QtRocket/gui/dialogs/plot/PlotDialog.h"
#include "QtRocket/gui/plot/CAPlot.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/plot/CAPlotConfiguration.h"
#include "QtRocket/plot/CAPlotModel.h"
#include "QtRocket/plot/PlotPreferences.h"
#include "QtRocket/rocket/RocketComponent.h"

namespace QtRocket::Gui
{

CAPlotDialog::CAPlotDialog(const GuiServices& services, CAPlotModel model, QWidget* parent)
  : PlotDialog(services, QString::fromLatin1(kGeometryName), parent),
    // CAPlotDialog.create(): the preference "Show data points" (false by default).
    m_plot(makeChild<CAPlot>(this, services, std::move(model),
                             PlotPreferences::isShowPoints(services.preferences())))
{
    setWindowTitle(QtStrings::fromUtf8(m_plot->model().getTitle()));
    // CAPlotDialog.create(): the preference "Show events" (true by default), which draws nothing
    // on this plot. No hook of PlotDialog's is overridden: no extras.
    build(*m_plot, PlotPreferences::isShowEvents(services.preferences()), {});
}

QString CAPlotDialog::plotTitle()
{
    //: CAPlotPanel.lbl.PlotTitle
    return tr("Component Analysis Plot");
}

CAPlotModel CAPlotDialog::plotModel(CADataBranch sweep, CAPlotConfiguration configuration,
                                    const RocketComponent& root)
{
    return {QtStrings::toUtf8(plotTitle()), std::move(sweep), std::move(configuration), root,
            CAPlot::translator()};
}

CAPlotDialog& CAPlotDialog::showPlot(const GuiServices& services, CAPlotModel model,
                                     QWidget& parent)
{
    auto* dialog = makeChild<CAPlotDialog>(&parent, services, std::move(model));
    // DISPOSE_ON_CLOSE: Close, Escape and the window's close button all finish the dialog.
    connect(dialog, &QDialog::finished, dialog, &QObject::deleteLater);
    dialog->open();
    return *dialog;
}

}  // namespace QtRocket::Gui

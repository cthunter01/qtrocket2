#include "QtRocket/gui/dialogs/optimization/OptimizationPlotDialog.h"

#include <memory>
#include <span>
#include <utility>

#include <QDialog>
#include <QHBoxLayout>
#include <QObject>
#include <QPushButton>
#include <QSize>
#include <QString>
#include <QVBoxLayout>
#include <QWidget>
#include <Qt>

#include "QtRocket/gui/dialogs/plot/PlotDialog.h"
#include "QtRocket/gui/plot/OptimizationPlot.h"
#include "QtRocket/gui/settings/WindowGeometry.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/widgets/StyledLabel.h"
#include "QtRocket/optimization/FunctionEvaluationData.h"
#include "QtRocket/optimization/OptimizationPoint.h"
#include "QtRocket/plot/OptimizationPlotModel.h"

namespace QtRocket::Gui
{

OptimizationPlotDialog::OptimizationPlotDialog(const GuiServices&    services,
                                               OptimizationPlotModel model, QWidget* parent)
  : QDialog(parent), m_plot(makeChild<OptimizationPlot>(this, services, std::move(model)))
{
    setObjectName(QString::fromLatin1(kGeometryName));
    setWindowTitle(title());

    // The chart ("span, grow, wrap para").
    auto* layout = makeChild<QVBoxLayout>(this);
    layout->setSpacing(0);
    layout->addWidget(m_plot, 1);
    layout->addSpacing(kParagraphGap);

    // The help text, then Close at the right.
    auto* bar = makeChild<QWidget>(this);
    bar->setObjectName(QStringLiteral("buttons"));
    auto* row = makeChild<QHBoxLayout>(bar);
    row->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(bar);
    m_help = makeChild<StyledLabel>(bar, helpText(), kSmallTextSize);
    m_help->setObjectName(QStringLiteral("label"));
    m_help->setTextFormat(Qt::PlainText);
    // QtRocket's text is longer than OpenRocket's one line: it wraps rather than widen the dialog.
    m_help->setWordWrap(true);
    row->addWidget(m_help, 1);

    //: button.close
    m_close = makeChild<QPushButton>(bar, tr("Close"));
    m_close->setObjectName(QStringLiteral("close"));
    m_close->setDefault(true);
    connect(m_close, &QPushButton::clicked, this, &QDialog::reject);
    row->addWidget(m_close, 0, Qt::AlignRight | Qt::AlignBottom);

    // GUIUtil.rememberWindowSize() and rememberWindowPosition(); without a remembered geometry,
    // pack(): the contents' size, the chart's the preferred one.
    m_geometry =
        makeChild<WindowGeometry>(this, services.preferences(), QString::fromLatin1(kGeometryName));
    if (!m_geometry->restored())
    {
        // The help text as tall as it wraps at that width: the chart gets its preferred height.
        const QSize hint = sizeHint();
        resize(hint.width(), hasHeightForWidth() ? heightForWidth(hint.width()) : hint.height());
    }
}

QString OptimizationPlotDialog::title()
{
    //: OptimizationPlotDialog.title
    return tr("Optimization results");
}

QString OptimizationPlotDialog::helpText()
{
    //: Not in OpenRocket: QtRocket's own text in place of
    //: OptimizationPlotDialog.lbl.zoomInstructions, which describes JFreeChart's gestures; these
    //: are rocketplot's (the user's decision U-M4-6); %1 is the name of the Control key (on macOS
    //: the Command key)
    return tr("left click drag to zoom area. shift-left click drag to pan. mouse wheel to zoom, "
              "%1-mouse wheel x axis only, shift-mouse wheel y axis only. double click to reset. "
              "right click for the menu.")
        .arg(PlotDialog::controlKeyName());
}

OptimizationPlotModel OptimizationPlotDialog::plotModel(
    std::span<const OptimizationPoint> path, std::span<const FunctionEvaluationData> evaluations,
    std::span<const std::shared_ptr<SimulationModifier>> modifiers,
    const OptimizableParameter& parameter, const Unit& parameterUnit, const RocketComponent& rocket)
{
    return {path,
            evaluations,
            modifiers,
            parameter,
            parameterUnit,
            rocket,
            OptimizationPlot::translator()};
}

OptimizationPlotDialog& OptimizationPlotDialog::showPlot(const GuiServices&    services,
                                                         OptimizationPlotModel model,
                                                         QWidget&              parent)
{
    auto* dialog = makeChild<OptimizationPlotDialog>(&parent, services, std::move(model));
    // DISPOSE_ON_CLOSE: Close, Escape and the window's close button all finish the dialog.
    connect(dialog, &QDialog::finished, dialog, &QObject::deleteLater);
    // APPLICATION_MODAL.
    dialog->setWindowModality(Qt::ApplicationModal);
    dialog->show();
    return *dialog;
}

}  // namespace QtRocket::Gui

#include "QtRocket/gui/main/ConfigDialogRequests.h"

#include <vector>

#include <QAction>
#include <QList>
#include <QObject>
#include <QString>

#include "QtRocket/gui/configdialog/ComponentConfigDialog.h"
#include "QtRocket/gui/configdialog/ConfigDialogHeaderActions.h"
#include "QtRocket/gui/main/DesignPanel.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/RocketActions.h"
#include "QtRocket/gui/main/UndoRedoActions.h"
#include "QtRocket/gui/main/WindowManager.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/rocket/RocketComponent.h"

namespace QtRocket::Gui
{

namespace
{

/// The context of the guarded slots.
[[nodiscard]] QString context()
{
    return QStringLiteral("Component configuration");
}

/// The actions of the header menu of the configuration dialogs shown for @p window
/// (RocketComponentConfig.createHeaderActionMenu(), RocketComponentConfig.java:251-256, of the
/// owner BasicFrame's RocketActions): the window's Scale (RocketActions' ScaleAction, the Edit
/// menu's item), a separator and Export as SVG, RocketActions' own action (getExportSVGAction():
/// the popup's, not the File menu's Export as > SVG); Java's Export as OBJ between them is not in
/// QtRocket. The separator is an action of @p window's, so that it outlives the menus of the
/// window's dialogs. Scale alone for a window without a design panel (no RocketActions).
[[nodiscard]] QList<QAction*> headerActions(MainWindow& window)
{
    QList<QAction*>          actions{window.menus().scaleAction()};
    const DesignPanel* const panel = window.componentDesignPanel();
    if (panel == nullptr)
    {
        return actions;
    }
    auto* separator = makeChild<QAction>(&window);
    separator->setObjectName(QStringLiteral("configDialogHeaderSeparator"));
    separator->setSeparator(true);
    actions.append(separator);
    actions.append(panel->rocketActions().exportSvgAction());
    return actions;
}

}  // namespace

ConfigDialogRequests::ConfigDialogRequests(WindowManager& windows, QObject* parent)
  : QObject(parent)
{
    for (MainWindow* const window : windows.windows())
    {
        connectWindow(*window);
    }
    connect(&windows, &WindowManager::windowOpened, this,
            guarded([this](MainWindow* window) { connectWindow(*window); }, context()));
}

void ConfigDialogRequests::connectWindow(MainWindow& window)
{
    // The requests hand over components that live during the emission only: direct
    // connections (the window and this object share the GUI thread).
    connect(&window, &MainWindow::configDialogRequested, this,
            guarded(
                [&window](RocketComponent* component, const std::vector<RocketComponent*>& others,
                          bool isNewComponent, bool rememberPreviousTab) {
                    // ComponentConfigDialog.showDialog(frame, document, component, ...).
                    ComponentConfigDialog::showDialog(window, window.services(), window.document(),
                                                      *component, others, isNewComponent,
                                                      rememberPreviousTab);
                },
                context()));
    connect(&window, &MainWindow::closeConfigDialogRequested, this,
            guarded([] { ComponentConfigDialog::disposeDialog(); }, context()));
    // The edits still being typed go into the design before the undo or redo replaces it.
    connect(
        &window.undoRedoActions(), &UndoRedoActions::aboutToUndoOrRedo, this,
        guarded([] { static_cast<void>(ComponentConfigDialog::commitPendingEdits()); }, context()));
    if (DesignPanel* const panel = window.componentDesignPanel(); panel != nullptr)
    {
        panel->setConfigDialogVisible([] { return ComponentConfigDialog::isDialogVisible(); });
    }
    ConfigDialogHeaderActions::install(window, headerActions(window));
}

}  // namespace QtRocket::Gui

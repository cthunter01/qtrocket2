#include "QtRocket/gui/main/ComponentAnalysisRequests.h"

#include <optional>

#include <QAction>
#include <QDialog>
#include <QObject>
#include <QString>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/dialogs/componentanalysis/ComponentAnalysisDialog.h"
#include "QtRocket/gui/figure/RocketPanel.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/WindowManager.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/MakeChild.h"

namespace QtRocket::Gui
{

namespace
{

/// The context of the guarded slots.
[[nodiscard]] QString context()
{
    return QStringLiteral("Component analysis");
}

}  // namespace

ComponentAnalysisRequests::ComponentAnalysisRequests(WindowManager& windows, QObject* parent)
  : QObject(parent)
{
    for (MainWindow* const window : windows.windows())
    {
        connectWindow(*window);
    }
    connect(&windows, &WindowManager::windowOpened, this,
            guarded([this](MainWindow* window) { connectWindow(*window); }, context()));
}

ComponentAnalysisRequests::~ComponentAnalysisRequests()
{
    // The dialog goes with its window, which goes later; it stops listening to the design now,
    // keeping nothing (no one is left to keep it for). Its signals no longer reach this object.
    if (ComponentAnalysisDialog* const dialog = m_dialog.data(); dialog != nullptr)
    {
        m_dialog = nullptr;
        disconnect(dialog, nullptr, this, nullptr);
        dialog->setRetainSettingsOnClose(false);
        dialog->close();
        dialog->deleteLater();
    }
}

void ComponentAnalysisRequests::connectWindow(MainWindow& window)
{
    // MainMenus makes the item disabled: it is served here, in every window.
    window.menus().componentAnalysisAction()->setEnabled(true);
    connect(&window, &MainWindow::componentAnalysisRequested, this,
            guarded([this, &window] { showDialog(window); }, context()));
    connect(&window, &MainWindow::closed, this,
            guarded([this, &window] { windowClosed(window); }, context()));
    // A window destroyed without its close (its WindowManager going: no closed()) takes its
    // design's kept settings along; the document outlives the window (WindowManager's Entry), so
    // its address cannot be another design's meanwhile. Only the address is kept: the window is
    // half destroyed when destroyed() comes.
    const OpenRocketDocument* const document = &window.document();
    connect(&window, &QObject::destroyed, this, [this, document] { forgetSettingsOf(document); });
}

ComponentAnalysisDialog* ComponentAnalysisRequests::showDialog(MainWindow& window)
{
    RocketPanel* const rocketPanel = window.componentRocketPanel();
    if (rocketPanel == nullptr)
    {
        return nullptr;
    }
    // Java's new dialog reads `document == retainedDocument ? retainedSettings : null` before the
    // dialog it replaces keeps its own (its windowClosed listener runs later): read first.
    OpenRocketDocument&                              document = window.document();
    std::optional<ComponentAnalysisDialog::Settings> initialSettings =
        m_retainedDocument == &document ? m_retainedSettings : std::nullopt;
    // Java's showDialog(): the dialog open now disposed, whichever window it is of, keeping its
    // settings for its design and its ranges for the new one (Java's statics, written live).
    if (ComponentAnalysisDialog* const open = m_dialog.data(); open != nullptr)
    {
        const bool sameDesign = &open->document() == &document;
        closeDialog(*open, true);
        if (sameDesign)
        {
            // The dialog of the same design continues the one it replaces (see the class
            // comment: Java's starts from the settings kept before, losing the open dialog's).
            initialSettings = m_retainedSettings;
        }
    }
    auto* const dialog = makeChild<ComponentAnalysisDialog>(
        &window, document, *rocketPanel, window.services(), initialSettings, m_ranges);
    m_dialog = dialog;
    // Java's windowClosed listener (setDefaultCloseOperation(DISPOSE_ON_CLOSE)).
    connect(dialog, &QDialog::finished, this,
            guarded([this, dialog] { dialogClosed(*dialog); }, context()));
    dialog->show();
    return dialog;
}

void ComponentAnalysisRequests::windowClosed(const MainWindow& window)
{
    // BasicFrame.closeAction()'s hideDialog(), for this window's dialog and design only
    // (OpenRocket bug 133: Java closes the dialog, and forgets the kept settings, whichever window
    // closes).
    if (ComponentAnalysisDialog* const open = m_dialog.data();
        open != nullptr && open->parentWidget() == &window)
    {
        closeDialog(*open, false);
    }
    forgetSettingsOf(&window.document());
}

void ComponentAnalysisRequests::forgetSettingsOf(const OpenRocketDocument* document) noexcept
{
    if (m_retainedDocument == document)
    {
        m_retainedDocument = nullptr;
        m_retainedSettings.reset();
    }
}

void ComponentAnalysisRequests::closeDialog(ComponentAnalysisDialog& dialog, bool retainSettings)
{
    dialog.setRetainSettingsOnClose(retainSettings);
    // A shown dialog's close is its done(), whose finished() takes what it keeps
    // (dialogClosed()); one that is hidden ends without finished(), so it is taken here.
    dialog.close();
    dialogClosed(dialog);
}

void ComponentAnalysisRequests::dialogClosed(ComponentAnalysisDialog& dialog)
{
    if (m_dialog.data() != &dialog)
    {
        return;
    }
    m_dialog = nullptr;
    // The ranges are the statics Java's spinners write: kept also when the settings are not.
    m_ranges = dialog.ranges();
    if (dialog.retainsSettingsOnClose())
    {
        m_retainedDocument = &dialog.document();
        m_retainedSettings = dialog.settings();
    }
    dialog.deleteLater();
}

}  // namespace QtRocket::Gui

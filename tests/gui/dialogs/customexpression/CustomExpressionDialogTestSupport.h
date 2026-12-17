#pragma once

// What the tests of the custom expressions' dialogs share (dialogs/customexpression/): the design
// of the probe expression-builder (tools/openrocket-probes), whose two custom expressions the
// Variable Selector's rows end with, a table's column read back in its rows' order, and a design
// window with its custom expressions dialog.

#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <QPointer>

#include "QtRocket/document/events/DocumentChangeEvent.h"
#include "QtRocket/gui/dialogs/customexpression/CustomExpressionDialog.h"
#include "QtRocket/simulation/customexpression/CustomExpression.h"
#include "QtRocket/util/Signal.h"
#include "TestGuiServices.h"
#include "TestTempDir.h"

class QAbstractItemModel;
class QString;

namespace QtRocket
{
class OpenRocketDocument;
}  // namespace QtRocket

namespace QtRocket::Gui
{
class CustomExpressionPanel;
class ExpressionSelectorDialog;
class GuiServices;
class MainWindow;
}  // namespace QtRocket::Gui

namespace QtRocket::Gui::Test
{

/// The design of the probe expression-builder: a new rocket (OpenRocketDocumentFactory::
/// createNewRocket()) with two custom expressions, as a design file brings them
/// (addCustomExpression()): "Builder probe energy" (symbol qtrProbeEk, unit J, ".5*m*Vt^2") and
/// "Builder probe odd" (qtrProbeOdd, "furlongs", "h"). Their symbols are the probe's own, so that
/// the types they register (OpenRocketDocument::getFlightDataTypes()) meet no other test's.
[[nodiscard]] std::unique_ptr<OpenRocketDocument> builderProbeDocument();

/// The display texts of @p model's column @p column, row by row, as UTF-8.
[[nodiscard]] std::vector<std::string> selectorColumnTexts(const QAbstractItemModel& model,
                                                           int                       column);

/// @p texts as strings, to compare with selectorColumnTexts() (an EXPECT_EQ of string_views
/// trips GCC's -Wnull-dereference).
[[nodiscard]] std::vector<std::string> selectorTexts(std::span<const std::string_view> texts);

/// Selects the row of @p selector's table whose text in the inserted column is @p text (as a
/// click on it does): whether there is one.
bool selectSelectorRow(const ExpressionSelectorDialog& selector, const QString& text);

/// A new rocket (OpenRocketDocumentFactory::createNewRocket()) with @p expressions, as a design
/// file brings them (addCustomExpression(): equal ones twice, the design saved).
[[nodiscard]] std::unique_ptr<OpenRocketDocument> designWithExpressions(
    std::span<const CustomExpression> expressions);

/// A design window (MainWindow, not shown) over test services and its design, with the custom
/// expressions dialog of the design as main/CustomExpressionRequests makes one (a child of the
/// window, not shown), a temporary directory of the test's own, and the count of the design's
/// change events since it was made. It closes the window (the dialog with it) before the design
/// goes, and then deletes what was given to deleteLater().
class CustomExpressionsWindow
{
public:
    explicit CustomExpressionsWindow(std::unique_ptr<OpenRocketDocument> document);
    ~CustomExpressionsWindow();
    CustomExpressionsWindow(const CustomExpressionsWindow&)            = delete;
    CustomExpressionsWindow& operator=(const CustomExpressionsWindow&) = delete;
    CustomExpressionsWindow(CustomExpressionsWindow&&)                 = delete;
    CustomExpressionsWindow& operator=(CustomExpressionsWindow&&)      = delete;

    [[nodiscard]] OpenRocketDocument& document() const noexcept { return *m_document; }
    /// The window; null once closeWindow() destroyed it.
    [[nodiscard]] MainWindow*                    window() const noexcept { return m_window.get(); }
    [[nodiscard]] TestGuiServices&               services() noexcept { return m_services; }
    [[nodiscard]] ScriptedUserPrompts&           prompts() noexcept { return m_services.prompts(); }
    [[nodiscard]] const QtRocket::Test::TempDir& directory() const noexcept { return m_directory; }

    /// The dialog; null once it is gone (closed and deleted, or with its window).
    [[nodiscard]] CustomExpressionDialog* dialog() const noexcept { return m_dialog.data(); }
    /// The dialog's panel; a test failure (BugError) when the dialog is gone.
    [[nodiscard]] CustomExpressionPanel& panel() const;

    /// Makes another dialog of the design over the window, with @p services (those of the test
    /// services with prompts of the test's own); dialog() is that one from now on.
    CustomExpressionDialog& openDialog(const GuiServices& services);

    /// The number of the design's change events (documentChanged()) since the window was made.
    [[nodiscard]] int events() const noexcept { return m_events; }

    /// Destroys the window, and the dialog with it, as a window closed meanwhile.
    void closeWindow();

private:
    TestGuiServices                     m_services;
    QtRocket::Test::TempDir             m_directory;
    std::unique_ptr<OpenRocketDocument> m_document;
    std::unique_ptr<MainWindow>         m_window;
    /// The dialog made last, which the window owns.
    CustomExpressionDialog*                              m_made{nullptr};
    QPointer<CustomExpressionDialog>                     m_dialog;
    int                                                  m_events{0};
    Signal<const DocumentChangeEvent&>::ScopedConnection m_eventCount;
};

}  // namespace QtRocket::Gui::Test

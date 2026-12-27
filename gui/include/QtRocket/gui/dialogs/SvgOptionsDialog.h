#pragma once

#include <optional>
#include <vector>

#include <QDialog>
#include <QObject>

#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/util/Uuid.h"

class QPushButton;
class QSplitter;
class QTabWidget;
class QWidget;

namespace QtRocket
{
class SvgExportOptions;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class SelectableComponentTreeView;
class SvgOptionPanel;

/// OpenRocket's SvgOptionsDialog (swing gui/export/SvgOptionsDialog.java), the question of the
/// SVG parts export (File > Export as > SVG, and "Export as SVG (.svg)" of the tree's popup and of
/// the configuration dialog's menu, through UserPrompts::askSvgExportOptions()): "SVG Export
/// Options", modal to the application, how the sheet is drawn and which components it holds.
/// - A split (splitPane), its divider where the user drags it: on the left the options
///   (optionsPanel, dialogs/SvgOptionPanel), kDividerLocation pixels wide when the dialog opens
///   (setDividerLocation(300); wider when the fields need more); on the right the tabs
///   (tabbedPane) with their one tab "Components" (SVGOptionPanel.tab.components,
///   componentsTabPanel): the design's tree (componentTree, a tree/SelectableComponentTreeView)
///   with kTreeGap pixels to its right, over "Select All" and "Select None"
///   (SVGOptionPanel.btn.selectAll and .selectNone; selectAllButton, selectNoneButton) at the
///   left. Both sides take part of a change of the dialog's width (their stretch factors,
///   kPanelShare and kTabsShare, for setResizeWeight(0.4); the deviations below say how it is
///   shared).
/// - Below, at the right, "Cancel" and then "OK" (cancel, ok), in Java's order on every platform.
/// The dialog is as large as its contents, and at least kMinimumWidth pixels wide (pack(), then
/// setSize(Math.max(600, getWidth()), getHeight())).
///
/// The tree offers the components the request offers (SvgRocketPartsExporter::
/// collectExportableComponents(), which Java's dialog collects itself), the others drawn
/// disabled, and starts with the request's selection as far as it is offered
/// (SvgOptionsDialog.java:57-65). "Select All" selects every offered component in the request's
/// order, the Rocket's row too (selectAllComponents(): setSelectionPaths() of the exportable
/// components; unlike the tree's own Ctrl+A, which leaves the Rocket out); "Select None" selects
/// none (clearSelection()).
///
/// OK commits a text still being typed in a field (Java: the focus loss of its editor) and closes
/// the dialog with the fields' values (exportOptions()) and the selected components
/// (selectedComponentIds(), in the order they were selected), isConfirmed(). With no component
/// selected it shows noSelectionMessage() through the prompts it is given, over itself (Java:
/// JOptionPane.showMessageDialog(SvgOptionsDialog.this, ...)), and stays open. Cancel, Escape and
/// the close button close it without an answer.
///
/// The objectNames are Java's field and variable names (optionsPanel, componentTree, tabbedPane,
/// splitPane, componentsTabPanel, selectAllButton, selectNoneButton, cancel, ok); the dialog's own
/// is SvgOptionsDialog.
///
/// Not ported:
/// - storePreferences() at OK (Java's dialog stores the part spacing and the crosshair size, and
///   its caller the other six): the dialog stores no preference, and the caller of
///   UserPrompts::askSvgExportOptions() stores all eight from the answer.
/// - setFromPreferences() and the panel's reading of the preferences: the request brings the
///   values the fields show (SvgOptionPanel says which values Java's two steps leave).
/// - getSelectedTab() and the tab index OK looks at: the dialog has one tab, and OK always wants a
///   component selected.
///
/// OpenRocket bug (to be numbered): SvgOptionsDialog's title and buttons are hard-coded English; no
/// Escape. Java gives the title "SVG Export Options" (SvgOptionsDialog.java:50) and the buttons
/// "Cancel" and "OK" (:106-107) as literals, where every other text of the dialog comes from
/// messages.properties, and binds no key, so that Escape does nothing. Here the three texts go
/// through tr(), and Escape closes the dialog as its close button does. No button is a default
/// button, as in Java: Return in a field commits the field and presses nothing.
///
/// Deviations from OpenRocket:
/// - The texts and Escape of the bug above.
/// - A change of the dialog's width is shared by the split's two sides in proportion to their
///   widths, about half each when the dialog opens (a QSplitter, whatever the stretch factors,
///   once its sizes are set); Java gives the options 40 % of it (setResizeWeight(0.4)). The exact
///   port of a JSplitPane, main/SplitPane, is in a later area than the dialogs.
/// - The stroke width's field shows the value the export takes (SvgOptionPanel).
/// - The tree's deviations are SelectableComponentTreeView's (no drag and drop, bug 134; Shift and
///   the arrow keys).
class SvgOptionsDialog final : public QDialog
{
    Q_OBJECT

public:
    /// The options' width when the dialog opens (setDividerLocation(300)).
    static constexpr int kDividerLocation = 300;
    /// The dialog's least width when it opens (Math.max(600, getWidth())).
    static constexpr int kMinimumWidth = 600;
    /// The sides' stretch factors, for setResizeWeight(0.4): 2 parts to the options, 3 to the
    /// tabs (the class comment says what a QSplitter makes of them).
    static constexpr int kPanelShare = 2;
    static constexpr int kTabsShare  = 3;
    /// The gap to the right of the tree (EmptyBorder(0, 0, 0, 10)).
    static constexpr int kTreeGap = 10;
    /// FlowLayout's gaps: around a row of buttons and between two of them.
    static constexpr int kButtonGap = 5;

    /// The question of @p request (see UserPrompts::SvgExportOptionsRequest), showing its message
    /// and the colour choosers through @p prompts, not shown yet. The request's document and
    /// preferences, and @p prompts, must outlive the dialog.
    /// @throws BugError when the request's document or preferences are null
    SvgOptionsDialog(const UserPrompts::SvgExportOptionsRequest& request, UserPrompts& prompts,
                     QWidget* parent = nullptr);
    ~SvgOptionsDialog() override;
    SvgOptionsDialog(const SvgOptionsDialog&)            = delete;
    SvgOptionsDialog& operator=(const SvgOptionsDialog&) = delete;
    SvgOptionsDialog(SvgOptionsDialog&&)                 = delete;
    SvgOptionsDialog& operator=(SvgOptionsDialog&&)      = delete;

    /// Asks the question of @p request, modal, parented to @p parent (or none), its message and
    /// colour choosers through @p prompts: the fields' values and the selected components (at
    /// least one, in the order they were selected) when OK closed it, nullopt for Cancel, Escape
    /// and the close button, and when its parent went while it was open
    /// (UserPrompts::askSvgExportOptions()).
    [[nodiscard]] static std::optional<UserPrompts::SvgExportChoice> ask(
        QWidget* parent, const UserPrompts::SvgExportOptionsRequest& request, UserPrompts& prompts);

    /// Whether OK closed the dialog (Java: the result of showDialog()).
    [[nodiscard]] bool isConfirmed() const noexcept { return m_confirmed; }
    /// The fields' values (Java: getExportOptions()).
    [[nodiscard]] SvgExportOptions exportOptions() const;
    /// The ids of the selected components, in the order they were selected (Java:
    /// getSelectedComponents()).
    [[nodiscard]] std::vector<Uuid> selectedComponentIds() const;

    [[nodiscard]] SvgOptionPanel&              optionsPanel() const noexcept { return *m_panel; }
    [[nodiscard]] QSplitter&                   splitPane() const noexcept { return *m_splitPane; }
    [[nodiscard]] QTabWidget&                  tabbedPane() const noexcept { return *m_tabbedPane; }
    [[nodiscard]] SelectableComponentTreeView& componentTree() const noexcept { return *m_tree; }
    [[nodiscard]] QPushButton& selectAllButton() const noexcept { return *m_selectAll; }
    [[nodiscard]] QPushButton& selectNoneButton() const noexcept { return *m_selectNone; }
    [[nodiscard]] QPushButton& cancelButton() const noexcept { return *m_cancel; }
    [[nodiscard]] QPushButton& okButton() const noexcept { return *m_ok; }

    /// The message of OK with no component selected (SvgOptionsDialog.java:122-128): WARNING,
    /// "No Components Selected" (SVGOptionPanel.noSelection.title), "Please select at least one
    /// component to export." (SVGOptionPanel.noSelection.message).
    [[nodiscard]] static UserPrompts::Message noSelectionMessage();

private:
    /// The split pane: the options at the left of the tabs.
    [[nodiscard]] QWidget* makeSplitPane(const UserPrompts::SvgExportOptionsRequest& request,
                                         UserPrompts&                                prompts);
    /// The tab "Components": the tree over the two buttons.
    [[nodiscard]] QWidget* makeComponentsTab(const UserPrompts::SvgExportOptionsRequest& request);
    /// The row of Cancel and OK.
    [[nodiscard]] QWidget* makeButtons();
    /// The dialog's size and the divider's place when it opens (pack() and the 600 pixels;
    /// setDividerLocation(300)).
    void packAndPlaceDivider();
    /// "Select All": every offered component, in the request's order.
    void selectAllComponents();
    /// "Select None".
    void selectNoneComponents();
    /// OK.
    void confirm();

    UserPrompts*                 m_prompts;
    std::vector<Uuid>            m_offered;
    SvgOptionPanel*              m_panel{nullptr};
    QSplitter*                   m_splitPane{nullptr};
    QTabWidget*                  m_tabbedPane{nullptr};
    SelectableComponentTreeView* m_tree{nullptr};
    QPushButton*                 m_selectAll{nullptr};
    QPushButton*                 m_selectNone{nullptr};
    QPushButton*                 m_cancel{nullptr};
    QPushButton*                 m_ok{nullptr};
    bool                         m_confirmed{false};
};

}  // namespace QtRocket::Gui

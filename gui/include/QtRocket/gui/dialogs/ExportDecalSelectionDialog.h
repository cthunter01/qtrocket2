#pragma once

#include <memory>
#include <optional>
#include <vector>

#include <QDialog>
#include <QSize>
#include <QString>

#include "QtRocket/gui/util/UserPrompts.h"

class QGroupBox;
class QLabel;
class QListWidget;
class QListWidgetItem;
class QPushButton;
class QWidget;

namespace QtRocket
{
class DecalImage;
}  // namespace QtRocket

namespace QtRocket::Gui
{

/// OpenRocket's ExportDecalSelectionDialog (swing gui/main/ExportDecalSelectionDialog.java), the
/// question of File > Save decal images... (main/DecalExport, through
/// UserPrompts::askExportDecals()): "Select decals" (ExportDecalSelectionDialog.title), modal to
/// the application, which of the design's decals to save. From the top (Java's BorderLayout(10,
/// 10) inside an empty border of 10):
/// - "Choose which decals to export and click OK." (ExportDecalSelectionDialog.instructions);
/// - the decals' list (decalList), each row a check box with the last part of the decal's name
///   (fileNameOf(): "BodyStripe.png" for "decals/BodyStripe.png"), all ticked, the first row
///   selected (one row at a time), at least kListWidth x kListHeight (Java's scroll pane's
///   preferred size); 10 pixels to its right the panel "Preview" (previewPanel,
///   ExportDecalSelectionDialog.preview.title) with the picture of the selected row (previewLabel,
///   kPreviewSize x kPreviewSize, the picture centred in it): the decal's image (its bytes,
///   DecalImage::getBytes(), as an image Qt reads) scaled to fit, never enlarged (previewSize()),
///   "Preview unavailable." (.preview.unavailable) when its bytes cannot be read, are no image or
///   are an SVG (util/DesignImageReader; Java's ImageIO reads none either), and "Select a decal to
///   see its preview." (.preview.none) while no row is selected;
/// - on the left "Select all" and "Select none" (.button.selectAll, .button.selectNone, 5 pixels
///   apart), on the right "OK" and "Cancel" (dlg.but.ok, dlg.but.cancel).
/// The dialog has the size of its content and cannot be resized (Java: pack(), setResizable(
/// false)).
///
/// The ticked decals are kept in the order they were ticked (Java's LinkedHashSet): the list's
/// order when the dialog opens and after "Select all", a decal ticked again goes last.
/// selectedDecals() gives them. A row's check box is ticked or unticked by a click on it, or by
/// Space for the selected row; a plain left press on a row selects it, also on its check box (Java:
/// the JList's own BasicListUI handler selects the pressed row, the dialog's MouseAdapter toggles
/// it), so the preview shows that row's decal. "Select all" ticks every row, "Select none" none. OK
/// closes the dialog with the ticked decals (isApproved()), unless none is ticked: then it shows
/// selectionRequiredMessage() through the prompts it is given (Java: JOptionPane.
/// showMessageDialog(dialog, ...)) and stays open. Cancel, Escape and the close button close it
/// without an answer.
///
/// The objectNames are Java's field names where it has one (decalList, previewLabel), else the
/// local variables' (selectAll, selectNone, okButton, cancelButton); the label of the instructions
/// is instructionsLabel and the preview's panel previewPanel.
///
/// Deviations from OpenRocket:
/// - A click ticks or unticks a row where Qt's list draws its check box (the style's indicator);
///   in Java a press within 24 pixels of the row's left edge toggles it.
/// - Escape closes the dialog as Cancel does (Java's dialog binds no key). No button is a default
///   button, so Return presses none, as in Java.
class ExportDecalSelectionDialog final : public QDialog
{
    Q_OBJECT

public:
    /// The preview's width and height (Java: the label's preferred size and scaleToFit()'s bound).
    static constexpr int kPreviewSize = 200;
    /// The list's least width and height (Java: the scroll pane's preferred size).
    static constexpr int kListWidth  = 350;
    static constexpr int kListHeight = 200;
    /// The gap around the content, between its parts and before the preview's panel.
    static constexpr int kGap = 10;
    /// The gap between the two buttons of each pair ("[]5[]").
    static constexpr int kButtonGap = 5;

    /// The question for @p decals (each listed and ticked, in their order), showing its message
    /// through @p prompts, not shown yet.
    /// @throws BugError when a decal is null or listed twice
    ExportDecalSelectionDialog(std::vector<std::shared_ptr<DecalImage>> decals,
                               UserPrompts& prompts, QWidget* parent = nullptr);
    ~ExportDecalSelectionDialog() override;
    ExportDecalSelectionDialog(const ExportDecalSelectionDialog&)            = delete;
    ExportDecalSelectionDialog& operator=(const ExportDecalSelectionDialog&) = delete;
    ExportDecalSelectionDialog(ExportDecalSelectionDialog&&)                 = delete;
    ExportDecalSelectionDialog& operator=(ExportDecalSelectionDialog&&)      = delete;

    /// Asks the question for the decals of @p request, modal, parented to @p parent (or none), its
    /// message through @p prompts: the ticked decals in their order when OK closed it (at least
    /// one), nullopt for Cancel, Escape and the close button, and when its parent went while it
    /// was open (UserPrompts::askExportDecals()).
    [[nodiscard]] static std::optional<std::vector<std::shared_ptr<DecalImage>>> ask(
        QWidget* parent, const UserPrompts::ExportDecalsRequest& request, UserPrompts& prompts);

    /// Whether OK closed the dialog (Java: isApproved()).
    [[nodiscard]] bool isApproved() const noexcept { return m_approved; }
    /// The ticked decals, in the order they were ticked (Java: getSelectedDecals()).
    [[nodiscard]] const std::vector<std::shared_ptr<DecalImage>>& selectedDecals() const noexcept
    {
        return m_selected;
    }

    [[nodiscard]] QLabel&      instructionsLabel() const noexcept { return *m_instructions; }
    [[nodiscard]] QListWidget& decalList() const noexcept { return *m_list; }
    [[nodiscard]] QGroupBox&   previewPanel() const noexcept { return *m_previewPanel; }
    [[nodiscard]] QLabel&      previewLabel() const noexcept { return *m_preview; }
    [[nodiscard]] QPushButton& selectAllButton() const noexcept { return *m_selectAll; }
    [[nodiscard]] QPushButton& selectNoneButton() const noexcept { return *m_selectNone; }
    [[nodiscard]] QPushButton& okButton() const noexcept { return *m_ok; }
    [[nodiscard]] QPushButton& cancelButton() const noexcept { return *m_cancel; }

    /// The size of the preview of a picture of @p source's size (Java: scaleToFit(image, 200,
    /// 200)): scaled by the factor that fits it into kPreviewSize x kPreviewSize, at most 1, each
    /// side rounded (Math.round) and at least 1.
    /// @throws BugError when a side of @p source is not positive
    [[nodiscard]] static QSize previewSize(const QSize& source);

    /// The name of @p decal's file, as the list shows it and the export names its file (Java: new
    /// File(decal.getName()).getName()): the last part of the decal's name, after the platform's
    /// separators ('/', and on Windows '\\' too), separators at its end dropped first.
    [[nodiscard]] static QString fileNameOf(const DecalImage& decal);

    /// The message of a Save decal images without a decal to save (Java: JOptionPane.
    /// showMessageDialog(parent, ExportDecalDialog.selection.required)): INFORMATION, JOptionPane's
    /// own title "Message", "Select at least one decal to export.". OK shows it with none ticked,
    /// and main/DecalExport for a design without decals.
    [[nodiscard]] static UserPrompts::Message selectionRequiredMessage();

protected:
    /// Selects the row a plain left press on the list lands on, also on its check box, before the
    /// list takes the press (see the class comment).
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    /// Keeps the order of the ticked decals when the check box of @p item changed (Java:
    /// toggleSelection()).
    void itemChanged(const QListWidgetItem& item);
    /// "Select all" and "Select none".
    void selectAll();
    void selectNone();
    /// OK's action.
    void approve();
    /// Shows the selected row's picture (Java: updatePreview()).
    void updatePreview();

    std::vector<std::shared_ptr<DecalImage>> m_decals;
    std::vector<std::shared_ptr<DecalImage>> m_selected;
    UserPrompts*                             m_prompts;
    bool                                     m_approved{false};
    QLabel*                                  m_instructions;
    QListWidget*                             m_list;
    QGroupBox*                               m_previewPanel;
    QLabel*                                  m_preview;
    QPushButton*                             m_selectAll;
    QPushButton*                             m_selectNone;
    QPushButton*                             m_ok;
    QPushButton*                             m_cancel;
};

}  // namespace QtRocket::Gui

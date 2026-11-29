#pragma once

#include <memory>

#include <QComboBox>
#include <QObject>

#include "QtRocket/gui/binding/AppearanceEditing.h"

class QEnterEvent;
class QEvent;
class QHideEvent;
class QMouseEvent;
class QWheelEvent;
class QWidget;

namespace QtRocket
{
class OpenRocketDocument;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class DecalListModel;
class DecalPreviewPopup;
class ObjectSelection;

/// The texture combo box of a section of the Appearance tab (OpenRocket's TextureComboBox, swing
/// gui/components/TextureComboBox.java, on a DecalModel): the items of its DecalListModel, which it
/// makes as its child ("<none>" and the document's decal images), at most 20 rows in the open list
/// (Java: setMaximumRowCount(20); Qt's maxVisibleItems, where the style lets the combo box decide).
///
/// The current item is the model's selected item (DecalListModel::selectedRow()), shown again
/// whenever the model tells of a change (DecalListModel::selectionChanged()). A choice of the
/// user's (QComboBox::activated: the open list, the keys, the wheel) chooses the item
/// (DecalListModel::choose()), also when it is the current one already (Java's
/// handleSelectionChange() writes a re-chosen item again), and then shows the model's selected item
/// again (what the choice gave, or what the model kept once it is invalid). A BugError of the
/// write (of the core, or of a listener of the rocket's event) is reported through Guard, under
/// the combo box's objectName(), and the combo box shows the model's selected item again.
///
/// The hover preview (a DecalPreviewPopup, the combo box's child; Java: its previewPopup):
/// - over the closed combo box (the pointer entering it or moving over it while the list is closed)
///   the preview of the current item, at the combo box's top right + 8 px (Java:
///   showSelectedPreview()); the pointer leaving it hides the preview while the list is closed;
/// - over an item of the open list the preview of that item, at the item's top right + 8 px; over
/// no
///   item, and when the pointer leaves the list, none (Java: handleListHover() and the list's
///   mouseExited());
/// - closing the list and hiding the combo box hide it (Java: popupMenuWillBecomeInvisible(),
///   popupMenuCanceled(), removeNotify()).
/// As in Java, the closed combo box shows its preview while it is disabled too (the pointer's entry
/// reaches a disabled widget; its moves do not).
///
/// Deviation from OpenRocket: the wheel chooses only while the combo box has the focus, which the
/// wheel does not give it (EnumComboBox's rule); Java's combo box takes no wheel.
class TextureComboBox final : public QComboBox
{
    Q_OBJECT

public:
    using Side = AppearanceEditing::Side;

    /// The texture combo box of the section @p side of the Appearance tab whose model @p editing
    /// (an ObjectSelection made with make<AppearanceEditing>()) edits components of
    /// @p document's rocket; see DecalListModel's constructor.
    /// @throws BugError as DecalListModel's constructor
    TextureComboBox(OpenRocketDocument& document, std::shared_ptr<ObjectSelection> editing,
                    Side side, QWidget* parent);
    ~TextureComboBox() override;
    TextureComboBox(const TextureComboBox&)            = delete;
    TextureComboBox& operator=(const TextureComboBox&) = delete;
    TextureComboBox(TextureComboBox&&)                 = delete;
    TextureComboBox& operator=(TextureComboBox&&)      = delete;

    /// The rows of the open list (Java: setMaximumRowCount(20)).
    static constexpr int kMaximumRowCount = 20;

    [[nodiscard]] DecalListModel&    decalModel() const noexcept { return *m_model; }
    [[nodiscard]] DecalPreviewPopup& previewPopup() const noexcept { return *m_previewPopup; }

    /// Shows the preview of the current item beside the combo box (Java: showSelectedPreview()).
    void showSelectedPreview();

    /// Shows the preview of the item @p row of the open list beside it (Java: handleListHover()).
    /// @throws BugError when @p row is not an item's
    void showRowPreview(int row);

    /// Hides the preview.
    void hidePreview();

    /// Closes the list, and the preview with it.
    void hidePopup() override;

    /// The moves of the pointer over the open list and its leaving it.
    bool eventFilter(QObject* watched, QEvent* event) override;

protected:
    void enterEvent(QEnterEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void hideEvent(QHideEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;

private:
    /// Whether the list is open (Java: isPopupVisible()).
    [[nodiscard]] bool isListShown() const;
    /// A choice of the user's on the combo box.
    void activatedByUser(int index);
    /// Shows the model's selected item.
    void showSelection();

    DecalListModel*    m_model;
    DecalPreviewPopup* m_previewPopup;
};

}  // namespace QtRocket::Gui

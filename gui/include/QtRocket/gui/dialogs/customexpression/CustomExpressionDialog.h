#pragma once

#include <QDialog>
#include <QObject>

#include "QtRocket/gui/util/GuiServices.h"

class QWidget;

namespace QtRocket
{
class OpenRocketDocument;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class CustomExpressionPanel;

/// The custom expressions dialog of a design (OpenRocket's CustomExpressionDialog, swing
/// gui/customexpression/; Tools > Custom expressions, BasicFrame.java:848-857): "Custom
/// Expressions" (customExpressionPanel.lbl.CustomExpressions, "customExpressionDialog"), modeless,
/// holding the design's CustomExpressionPanel ("customExpressionPanel"), whose rows and buttons
/// edit the design's custom expressions.
///
/// Made over the design's window (Java's owner: the dialog stays over it), with the window's
/// document and services, which must outlive it (the window goes before its document, and takes
/// its child dialog with it). Its maker shows it (show()). As GUIUtil.setDisposableDialogOptions()
/// sets Java's: the panel's Close, Escape and the window's close button close it, and a closed
/// dialog deletes itself (Qt::WA_DeleteOnClose: Java's DISPOSE_ON_CLOSE); no button is the default
/// one; its first size is its contents' (Java's pack()).
///
/// One per window: main/CustomExpressionRequests keeps the dialog of each window, where OpenRocket
/// opens another at every request (plan 14.2, decision O-M7-7: no process-wide state).
///
/// Deviation from OpenRocket: placed by Qt over its window (Java: setLocationRelativeTo(owner)).
class CustomExpressionDialog final : public QDialog
{
    Q_OBJECT

public:
    /// The dialog of @p document's expressions, with @p services (the window's), a child of
    /// @p parent (the design's window). Not shown yet.
    CustomExpressionDialog(OpenRocketDocument& document, const GuiServices& services,
                           QWidget* parent);
    ~CustomExpressionDialog() override;
    CustomExpressionDialog(const CustomExpressionDialog&)            = delete;
    CustomExpressionDialog& operator=(const CustomExpressionDialog&) = delete;
    CustomExpressionDialog(CustomExpressionDialog&&)                 = delete;
    CustomExpressionDialog& operator=(CustomExpressionDialog&&)      = delete;

    /// The design whose expressions the dialog edits.
    [[nodiscard]] OpenRocketDocument& document() const noexcept { return *m_document; }

    /// The panel of the rows and the buttons.
    [[nodiscard]] CustomExpressionPanel& panel() const noexcept { return *m_panel; }

private:
    OpenRocketDocument*    m_document;
    CustomExpressionPanel* m_panel;
};

}  // namespace QtRocket::Gui

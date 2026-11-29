#pragma once

#include <optional>

#include <QDialog>

#include "QtRocket/gui/util/UserPrompts.h"

class QLabel;
class QPushButton;
class QWidget;

namespace QtRocket::Gui
{

/// OpenRocket's question of RocketPanel.showCaptureDesignViewDialog(): "Capture Design View"
/// (RocketPanel.dlg.captureDesignView.title), modal to the application, the label "Where would
/// you like to save the design view screenshot to?" and 15 pixels below it a row of two buttons
/// that share its width (MigLayout "fill, ins 15", "[grow]", "[]15[]"; the row "ins 0",
/// "[grow][grow]"): "Save to file" (Icons FILE_SAVE) and "Copy to clipboard" (Icons EDIT_COPY).
/// Each button closes the question with its destination (destination()); the close button
/// closes it without one. The capture itself is DesignViewCapture's, after the question has
/// closed (WidgetUserPrompts::askCaptureDestination()).
///
/// Deviations from OpenRocket:
/// - Escape closes the question as the close button does (Java's dialog binds no key).
/// - The question is centred over its parent's window (Java: over the design view).
/// Neither button is a default button, so Return presses neither (a Swing JDialog without a
/// default button), Space the one with the focus, as in Java.
class CaptureDesignViewDialog final : public QDialog
{
    Q_OBJECT

public:
    /// The gap around the content and between the label and the buttons ("ins 15", "15").
    static constexpr int kGap = 15;

    /// The question, not shown yet.
    explicit CaptureDesignViewDialog(QWidget* parent = nullptr);
    ~CaptureDesignViewDialog() override;
    CaptureDesignViewDialog(const CaptureDesignViewDialog&)            = delete;
    CaptureDesignViewDialog& operator=(const CaptureDesignViewDialog&) = delete;
    CaptureDesignViewDialog(CaptureDesignViewDialog&&)                 = delete;
    CaptureDesignViewDialog& operator=(CaptureDesignViewDialog&&)      = delete;

    /// Asks the question, modal, parented to @p parent (or none): the destination chosen,
    /// nullopt when it was closed without one (also when its parent went while it was open).
    [[nodiscard]] static std::optional<UserPrompts::CaptureDestination> ask(QWidget* parent);

    /// The destination of the button that closed the question; nullopt until one did.
    [[nodiscard]] std::optional<UserPrompts::CaptureDestination> destination() const noexcept
    {
        return m_destination;
    }

    /// The label ("messageLabel").
    [[nodiscard]] QLabel& messageLabel() const noexcept { return *m_message; }
    /// "Save to file" ("saveToFileButton").
    [[nodiscard]] QPushButton& saveToFileButton() const noexcept { return *m_saveToFile; }
    /// "Copy to clipboard" ("copyToClipboardButton").
    [[nodiscard]] QPushButton& copyToClipboardButton() const noexcept { return *m_copyToClipboard; }

private:
    /// A button's action: dialog.dispose() with @p destination.
    void choose(UserPrompts::CaptureDestination destination);

    QLabel*                                        m_message;
    QPushButton*                                   m_saveToFile;
    QPushButton*                                   m_copyToClipboard;
    std::optional<UserPrompts::CaptureDestination> m_destination;
};

}  // namespace QtRocket::Gui

#pragma once

#include <optional>

#include <QDialog>
#include <QObject>

#include "QtRocket/print/PaperSize.h"
#include "QtRocket/print/PrintSettings.h"

class QComboBox;
class QPushButton;
class QWidget;

namespace QtRocket::Gui
{

class ColorChooserButton;
class UserPrompts;

/// OpenRocket's PrintSettingsDialog (swing gui/dialogs/PrintSettingsDialog.java), which the print
/// dialog's "Settings" button opens: "Print settings", modal to the application and as large as
/// its contents (pack()):
/// - "Template fill color:" and "Template border color:", each with a colour button
///   (fillColorButton, borderColorButton), a paragraph gap apart;
/// - "Paper size:" with the ten papers (sizeCombo, kAllPaperSizes) and "Paper orientation:" with
///   the two orientations (orientCombo), both combo boxes as wide as the dialog lets them;
/// - at the right "Reset" (resetButton) and then "Close" (closeButton, the default button), in
///   Java's order on every platform.
/// The names in brackets are the objectNames, Java's variable names; the dialog's own is
/// PrintSettingsDialog.
///
/// The dialog edits print settings it holds by value (settings()): a control the user changes is
/// in them at once, as in Java, and there is no Cancel: Close, Escape and the window's close
/// button all keep the edits. It reads and stores no preference; its caller does
/// (settings/PrintSettingsPreferences; Java's print dialog around this one, PrintDialog.java:
/// 181-185). Reset puts new print settings in their place (new PrintSettings()): the default
/// colours, the default paper size (the one given, Java's PaperSize.getDefault(), not always A4)
/// and portrait.
///
/// OpenRocket bug fixed here: bug 249, "The print settings' Reset does not reset the two combo
/// boxes" (PrintSettingsDialog.java:94-105: the settings are reset, but only the two colour
/// buttons are set again, so that the combo boxes go on showing a paper and an orientation which
/// the settings no longer have, and choosing the ones shown changes nothing). Here Reset sets all
/// four controls from the new settings.
///
/// Deviations from OpenRocket:
/// - A colour changes when its dialog is closed with OK; Java's changes with every colour touched
///   in the chooser, and Cancel puts the first one back (widgets/ColorChooserButton).
/// - MigLayout's paragraph gap is kParagraphGap pixels.
class PrintSettingsDialog final : public QDialog
{
    Q_OBJECT

public:
    /// MigLayout's paragraph gap ("wrap para"), between two rows; twice as much below the second
    /// colour and below the orientation ("wrap para*2").
    static constexpr int kParagraphGap = 12;

    /// The dialog of @p settings, not shown yet. Reset gives the paper @p defaultPaperSize; the
    /// colour buttons ask @p prompts, which must outlive the dialog.
    PrintSettingsDialog(const PrintSettings& settings, PaperSize defaultPaperSize,
                        UserPrompts& prompts, QWidget* parent = nullptr);
    ~PrintSettingsDialog() override;
    PrintSettingsDialog(const PrintSettingsDialog&)            = delete;
    PrintSettingsDialog& operator=(const PrintSettingsDialog&) = delete;
    PrintSettingsDialog(PrintSettingsDialog&&)                 = delete;
    PrintSettingsDialog& operator=(PrintSettingsDialog&&)      = delete;

    /// Shows the dialog of @p settings, modal, parented to @p parent (or none), and returns the
    /// settings as they are when it is closed, however it was closed; nullopt only when the
    /// dialog was destroyed with its parent while it was open.
    [[nodiscard]] static std::optional<PrintSettings> edit(QWidget*             parent,
                                                           const PrintSettings& settings,
                                                           PaperSize            defaultPaperSize,
                                                           UserPrompts&         prompts);

    /// The settings as edited so far.
    [[nodiscard]] const PrintSettings& settings() const noexcept { return m_settings; }

    /// The widgets, in the order of the dialog.
    [[nodiscard]] ColorChooserButton& fillColorButton() const noexcept { return *m_fillColor; }
    [[nodiscard]] ColorChooserButton& borderColorButton() const noexcept { return *m_borderColor; }
    [[nodiscard]] QComboBox&          sizeCombo() const noexcept { return *m_size; }
    [[nodiscard]] QComboBox&          orientCombo() const noexcept { return *m_orientation; }
    [[nodiscard]] QPushButton&        resetButton() const noexcept { return *m_reset; }
    [[nodiscard]] QPushButton&        closeButton() const noexcept { return *m_close; }

private:
    /// The row of Reset and Close.
    [[nodiscard]] QWidget* makeButtons();
    /// Connects the controls to the settings.
    void connectControls();
    /// Reset.
    void reset();
    /// Shows the settings' values in all four controls.
    void showSettings();

    PrintSettings       m_settings;
    PaperSize           m_defaultPaperSize;
    ColorChooserButton* m_fillColor;
    ColorChooserButton* m_borderColor;
    QComboBox*          m_size;
    QComboBox*          m_orientation;
    QPushButton*        m_reset{nullptr};
    QPushButton*        m_close{nullptr};
};

}  // namespace QtRocket::Gui

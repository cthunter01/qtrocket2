#pragma once

#include <optional>

#include <QDialog>
#include <QObject>

#include "QtRocket/gui/util/UserPrompts.h"

class QCheckBox;
class QDoubleSpinBox;
class QGridLayout;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QWidget;

namespace QtRocket::Gui
{

class ColorChooserButton;

/// OpenRocket's TextureCreationDialog (swing gui/configdialog/TextureCreationDialog.java): "Create
/// texture" (AppearanceCfg.createTexture.dialog.title), which the Appearance tab's Create texture
/// asks (UserPrompts::askTextureCreation(), configdialog/DecalFileActions::createTexture()) before
/// it makes a texture. Java's is a JOptionPane OK_CANCEL_OPTION of PLAIN_MESSAGE (no icon), modal
/// to the application; its panel, two columns ("[right][grow]": a right-aligned label, then its
/// field), from the top:
/// - "Resolution (DPI):" (AppearanceCfg.createTexture.lbl.dpi, "dpiLabel") and its spin box
///   ("dpiSpinner", 10 to 2000 in steps of 10, shown without decimals), both with the tooltip
///   AppearanceCfg.createTexture.lbl.ttip.dpi;
/// - "File name:" (.lbl.filename) and the text field ("fileNameField", 20 columns wide, growing);
/// - "Reset texture transforms" (.lbl.resetTransforms, "resetTransformsCheckbox", with its
///   tooltip), under the fields;
/// - for a fin set (TextureCreationRequest::finSet) also "Draw component outline" (.lbl.outline,
///   "outlineCheckbox"), "Outline width (px):" (.lbl.outlineWidth, "outlineWidthLabel") with its
///   spin box ("outlineWidthSpinner", 0 to 50) and "Outline color" (.lbl.outlineColor,
///   "outlineColorLabel") with its ColorChooserButton ("outlineColorButton", which asks the
///   prompts it is given), each with its tooltip. The width, the colour and their labels are
///   enabled while the outline is drawn; when the dialog opens, the colour's label is enabled
///   whatever the box (kept as Java: its first enable list leaves the label out).
/// The fields start with the request's values (the stored preferences and the component's slug,
/// which the caller gives); OK ("okButton", the default button, which has the focus as Java's
/// initial option) answers them (settings()), Cancel ("cancelButton"), Escape and the close button
/// answer nullopt (JOptionPane's CANCEL_OPTION and CLOSED_OPTION).
///
/// Deviations from OpenRocket:
/// - The resolution: both answer the whole number the field shows (Java's OK commits the shown
///   text, dpiSpinner.commitEdit(), so a stored 155.5, shown "156", answers and is stored as 156,
///   as here). What differs: a stored value halfway between two whole numbers is shown rounded half
///   to even in Java (154.5 shows "154") and half away from zero here ("155"); and a fraction
///   cannot be typed here (Qt's validator refuses the digit after the point: typed "155.5" answers
///   155, where Java's field rounds it to 156).
/// - A resolution or a width typed outside its range (or no number): both put the text back to the
///   last valid value when the field loses the focus (Java's JFormattedTextField COMMIT_OR_REVERT),
///   so a click on OK answers the last valid value in both, and Java never shows its
///   AppearanceCfg.createTexture.msg.invalidDpi "Enter a DPI value greater than zero." (neither OK
///   nor Enter reaches it). What differs: in Java, Enter on an edited invalid text leaves the
///   dialog open with the text, and Enter on an edited valid text only commits it (a second Enter
///   presses OK); here Enter takes the text, or puts it back, and presses OK at once. And Qt's
///   validator refuses a key that cannot give a number in the range, so typing "5000" leaves
///   "500" (answered 500, where Java's OK answers the last valid value), and a letter cannot be
///   typed.
/// - A request outside the ranges (preferences edited by hand: a resolution below 10 or above
///   2000, a width above 50) is shown at the nearest bound. Java's SpinnerNumberModel throws
///   (IllegalArgumentException) and the application's error dialog shows in place of the dialog:
///   an OpenRocket bug found while porting that crashes Create texture (fixed).
/// - The dialog's size is its contents' (QDialogButtonBox in the platform's order of OK and
///   Cancel), not JOptionPane's layout.
///
/// The dialog is not told a component: a parent destroyed while it is open takes it along, and
/// ask() then answers nullopt.
class TextureCreationDialog final : public QDialog
{
    Q_OBJECT

public:
    /// The bounds and step of the resolution (Java's SpinnerNumberModel(.., 10d, 2000d, 10d)).
    static constexpr double kMinimumDpi = 10.0;
    static constexpr double kMaximumDpi = 2000.0;
    static constexpr double kDpiStep    = 10.0;
    /// The bounds of the outline's width (SpinnerNumberModel(.., 0, 50, 1)).
    static constexpr int kMaximumOutlineWidth = 50;
    /// The file name field's width in columns (Java's JTextField(20)).
    static constexpr int kFileNameColumns = 20;

    /// The dialog of @p request, whose colour button asks @p prompts (which must outlive it); not
    /// shown yet.
    TextureCreationDialog(const UserPrompts::TextureCreationRequest& request, UserPrompts& prompts,
                          QWidget* parent = nullptr);
    ~TextureCreationDialog() override;
    TextureCreationDialog(const TextureCreationDialog&)            = delete;
    TextureCreationDialog& operator=(const TextureCreationDialog&) = delete;
    TextureCreationDialog(TextureCreationDialog&&)                 = delete;
    TextureCreationDialog& operator=(TextureCreationDialog&&)      = delete;

    /// Asks @p request, modal, parented to @p parent (or none), the colour through @p prompts: the
    /// fields of OK, or nullopt for Cancel, Escape, the close button and a parent destroyed while
    /// it is open (the dialog is made for the call: ModalDialog).
    [[nodiscard]] static std::optional<UserPrompts::TextureCreationSettings> ask(
        QWidget* parent, const UserPrompts::TextureCreationRequest& request, UserPrompts& prompts);

    /// The fields as OK answers them now: the resolution, the file name as typed and "Reset
    /// texture transforms"; for a fin set the outline box, its width and colour, otherwise false,
    /// 0 and the request's colour (Java: the stored colour).
    [[nodiscard]] UserPrompts::TextureCreationSettings settings() const;

    /// OK: the spin boxes take their typed texts first (Java: dpiSpinner.commitEdit()).
    void accept() override;

    /// The widgets; the outline's are null for a component that is no fin set.
    [[nodiscard]] QLabel&             dpiLabel() const noexcept { return *m_dpiLabel; }
    [[nodiscard]] QDoubleSpinBox&     dpiSpinner() const noexcept { return *m_dpi; }
    [[nodiscard]] QLabel&             fileNameLabel() const noexcept { return *m_fileNameLabel; }
    [[nodiscard]] QLineEdit&          fileNameField() const noexcept { return *m_fileName; }
    [[nodiscard]] QCheckBox&          resetTransformsBox() const noexcept { return *m_reset; }
    [[nodiscard]] QCheckBox*          outlineBox() const noexcept { return m_outline; }
    [[nodiscard]] QLabel*             outlineWidthLabel() const noexcept { return m_widthLabel; }
    [[nodiscard]] QSpinBox*           outlineWidthSpinner() const noexcept { return m_width; }
    [[nodiscard]] QLabel*             outlineColorLabel() const noexcept { return m_colorLabel; }
    [[nodiscard]] ColorChooserButton* outlineColorButton() const noexcept { return m_color; }
    [[nodiscard]] QPushButton&        okButton() const noexcept { return *m_ok; }
    [[nodiscard]] QPushButton&        cancelButton() const noexcept { return *m_cancel; }

private:
    /// The outline's rows of a fin set, from @p row of @p grid on.
    void addOutlineFields(QWidget& panel, QGridLayout& grid, int row, UserPrompts& prompts);
    /// The width, the colour and their labels enabled while the outline is drawn (Java's action
    /// listener of the box).
    void refreshOutlineEnabled();

    UserPrompts::TextureCreationRequest m_request;
    QLabel*                             m_dpiLabel{nullptr};
    QDoubleSpinBox*                     m_dpi{nullptr};
    QLabel*                             m_fileNameLabel{nullptr};
    QLineEdit*                          m_fileName{nullptr};
    QCheckBox*                          m_reset{nullptr};
    QCheckBox*                          m_outline{nullptr};
    QLabel*                             m_widthLabel{nullptr};
    QSpinBox*                           m_width{nullptr};
    QLabel*                             m_colorLabel{nullptr};
    ColorChooserButton*                 m_color{nullptr};
    QPushButton*                        m_ok{nullptr};
    QPushButton*                        m_cancel{nullptr};
};

}  // namespace QtRocket::Gui

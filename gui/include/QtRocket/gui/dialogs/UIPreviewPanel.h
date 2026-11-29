#pragma once

#include <QGroupBox>
#include <QObject>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QWidget;

namespace QtRocket::Gui
{

/// The UI page's preview of the interface's font (OpenRocket's UIPreviewPanel, swing
/// gui/dialogs/preferences/): the titled group "UI Preview" (Java: an etched TitledBorder) with a
/// sample of each kind of widget, which do nothing (Java's MigLayout("fill, wrap 2",
/// "[grow][grow]")):
/// - the bold heading "Preview Heading", two points larger than the text (heading), and "This is
///   how your text will look" (normalText), each over both columns, 15 pixels above the next row;
/// - the button "Sample Button" (button) beside the field "Sample Text Input" (textField), the
///   combo box "Combo Box Item 1" / "Combo Box Item 2" (comboBox) beside a spin box of 42 in 0 to
///   100 (spinner), each widget as wide as its column;
/// - the ticked check box "Sample Checkbox" (checkBox) over both columns, 15 pixels above the
///   group's bottom.
///
/// updatePreview() shows its widgets in a font of the given point size (Java: updatePreview(),
/// GUIUtil.createUIFont()): the application font (QGuiApplication::font(), the platform's or the
/// one the start applied) with that size, the heading bold and two points larger. The application
/// font itself is never changed: the UI page's "Font Size" applies at the next start.
///
/// Deviation from OpenRocket: the font is the application font in the size alone. OpenRocket's
/// preview font also has the page's "Font Style" (a weight of its bundled Inter font) and
/// "Character Spacing" (its tracking), which QtRocket leaves out (the user's decision U-M5-4).
class UIPreviewPanel final : public QGroupBox
{
    Q_OBJECT

public:
    /// How much larger the heading is than the text, in points (Java: deriveFont(BOLD, size +
    /// 2f)).
    static constexpr int kHeadingIncrease = 2;
    /// The gap below the text and below the check box, in pixels (Java: "wrap 15").
    static constexpr int kGroupGap = 15;
    /// The sample spin box's value and bounds (Java: SpinnerNumberModel(42, 0, 100, 1)).
    static constexpr int kSpinnerValue   = 42;
    static constexpr int kSpinnerMinimum = 0;
    static constexpr int kSpinnerMaximum = 100;

    /// The group with its widgets in the application font, until the first updatePreview().
    explicit UIPreviewPanel(QWidget* parent = nullptr);
    ~UIPreviewPanel() override;
    UIPreviewPanel(const UIPreviewPanel&)            = delete;
    UIPreviewPanel& operator=(const UIPreviewPanel&) = delete;
    UIPreviewPanel(UIPreviewPanel&&)                 = delete;
    UIPreviewPanel& operator=(UIPreviewPanel&&)      = delete;

    /// Shows every widget in the application font with the point size @p pointSize, the heading
    /// bold in @p pointSize + kHeadingIncrease (see the class comment).
    /// @throws BugError for a size that is not positive
    void updatePreview(int pointSize);
    /// The point size updatePreview() was given last; 0 before it was called.
    [[nodiscard]] int previewFontSize() const noexcept { return m_pointSize; }

    [[nodiscard]] QLabel&      heading() const noexcept { return *m_heading; }
    [[nodiscard]] QLabel&      normalText() const noexcept { return *m_normalText; }
    [[nodiscard]] QPushButton& button() const noexcept { return *m_button; }
    [[nodiscard]] QLineEdit&   textField() const noexcept { return *m_textField; }
    [[nodiscard]] QComboBox&   comboBox() const noexcept { return *m_comboBox; }
    [[nodiscard]] QSpinBox&    spinner() const noexcept { return *m_spinner; }
    [[nodiscard]] QCheckBox&   checkBox() const noexcept { return *m_checkBox; }

private:
    QLabel*      m_heading{nullptr};
    QLabel*      m_normalText{nullptr};
    QPushButton* m_button{nullptr};
    QLineEdit*   m_textField{nullptr};
    QComboBox*   m_comboBox{nullptr};
    QSpinBox*    m_spinner{nullptr};
    QCheckBox*   m_checkBox{nullptr};
    int          m_pointSize{0};
};

}  // namespace QtRocket::Gui

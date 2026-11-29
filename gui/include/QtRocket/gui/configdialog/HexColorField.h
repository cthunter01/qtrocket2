#pragma once

#include <optional>

#include <QLineEdit>
#include <QObject>
#include <QString>

#include "QtRocket/util/Color.h"

class QWidget;

namespace QtRocket::Gui
{

/// The hexadecimal text field beside a colour button of the Appearance tab (OpenRocket's
/// PlaceholderTextField(7) with AppearancePanel's HexColorListener, swing
/// gui/configdialog/AppearancePanel.java:195-228, 290-293 and 579-582): the 2D figure colour's and
/// each section's paint.
///
/// It shows a colour as ColorConversion::toHexColor() writes it ("#RGB" when each channel's two
/// digits are equal, else "#RRGGBB"), or nothing for no colour (showColor(); Java's
/// toHexColor(null)); its placeholder is "Hex color" (AppearanceCfg.placeholder.HexColor), its
/// tooltip "Hexadecimal representation of the color" (AppearanceCfg.ttip.HexColor), and it is
/// seven characters wide (Java: setColumns(7)). The panel shows its colour again whenever it
/// changes.
///
/// A commit (commit(): Enter or the loss of the focus, QLineEdit::editingFinished, as Java's
/// action and focus listeners; and the dialog's commit of its pending edits before OK) reads the
/// text:
/// - the field is disabled (its section's "Use default appearance" or "Use default style" ticked):
///   nothing, and the text shown comes back. On macOS a click on the box leaves the focus in the
///   field, and the box disables the field before the loss of the focus commits it, which would
///   otherwise write the typed colour after the box and lose the tick (Java's click takes the
///   focus first, so the text is written before the box, whose default wins);
/// - the text shown is still there (not edited): nothing (OpenRocket bug 58, fixed: Java parses
///   the text on every Enter and focus loss and writes the colour back, opaque);
/// - a colour fromHexColor() reads ("#RGB", "RRGGBB", ...): colorTyped() with that colour and the
///   alpha of the colour shown (OpenRocket bug 58, fixed: Java's colour is opaque, so leaving the
///   field makes a translucent paint opaque and its opacity jumps to 100 %);
/// - any other text, a blank one too: the text shown comes back (Java: the component's colour's
///   text again), and nothing is written.
/// The panel writes the colour (ColorBinding::setColor(), which skips the colour it holds already).
///
/// GUI thread only.
class HexColorField final : public QLineEdit
{
    Q_OBJECT

public:
    /// The width in characters (Java: PlaceholderTextField(7)).
    static constexpr int kColumns = 7;

    explicit HexColorField(QWidget* parent);
    ~HexColorField() override;
    HexColorField(const HexColorField&)            = delete;
    HexColorField& operator=(const HexColorField&) = delete;
    HexColorField(HexColorField&&)                 = delete;
    HexColorField& operator=(HexColorField&&)      = delete;

    /// Shows @p color (nothing for nullopt) as the text a commit compares with (see the class
    /// comment).
    void showColor(const std::optional<Color>& color);

    /// The colour shown last; nullopt for none.
    [[nodiscard]] const std::optional<Color>& shownColor() const noexcept { return m_shown; }

    /// The text shown last.
    [[nodiscard]] const QString& shownText() const noexcept { return m_shownText; }

    /// Commits the text (see the class comment): true when it emitted colorTyped().
    bool commit();

Q_SIGNALS:
    /// The user typed @p color (with the alpha of the colour shown) and committed it.
    void colorTyped(const QtRocket::Color& color);

private:
    std::optional<Color> m_shown;
    QString              m_shownText;
};

}  // namespace QtRocket::Gui

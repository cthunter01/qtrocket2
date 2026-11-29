#include "QtRocket/gui/configdialog/HexColorField.h"

#include <optional>

#include <QFontMetrics>
#include <QLineEdit>
#include <QObject>
#include <QString>
#include <QWidget>

#include "QtRocket/gui/util/ColorConversion.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/util/Color.h"

namespace QtRocket::Gui
{

HexColorField::HexColorField(QWidget* parent) : QLineEdit(parent)
{
    //: AppearanceCfg.placeholder.HexColor
    setPlaceholderText(tr("Hex color"));
    //: AppearanceCfg.ttip.HexColor
    setToolTip(tr("Hexadecimal representation of the color"));
    // Java: PlaceholderTextField(7), seven columns wide.
    setMinimumWidth(fontMetrics().averageCharWidth() * kColumns);
    // Enter and the loss of the focus (Java's action and focus listeners).
    connect(this, &QLineEdit::editingFinished, this,
            guarded([this] { static_cast<void>(commit()); }, QStringLiteral("HexColor")));
}

HexColorField::~HexColorField() = default;

void HexColorField::showColor(const std::optional<Color>& color)
{
    m_shown     = color;
    m_shownText = color.has_value() ? ColorConversion::toHexColor(*color) : QString();
    setText(m_shownText);
}

bool HexColorField::commit()
{
    // A field its box disabled (a default ticked) writes nothing: on macOS the click on the box
    // leaves the focus here, and the loss of the focus that the disabling brings would write the
    // typed colour after the box, which would lose the tick (Java's click takes the focus first).
    if (!isEnabled())
    {
        setText(m_shownText);
        return false;
    }
    const QString typed = text();
    // OpenRocket bug 58, fixed: an unchanged text writes nothing.
    if (typed == m_shownText)
    {
        return false;
    }
    const std::optional<Color> parsed = ColorConversion::fromHexColor(typed);
    if (!parsed.has_value())
    {
        setText(m_shownText);  // Java: the colour's own text again
        return false;
    }
    // OpenRocket bug 58, fixed: the typed colour keeps the alpha of the colour shown.
    const int alpha = m_shown.has_value() ? m_shown->alpha() : parsed->alpha();
    Q_EMIT colorTyped(Color(parsed->red(), parsed->green(), parsed->blue(), alpha));
    return true;
}

}  // namespace QtRocket::Gui

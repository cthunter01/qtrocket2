#pragma once

#include <optional>

#include <QObject>
#include <QSize>
#include <QString>
#include <QTextBrowser>
#include <QUrl>

#include "QtRocket/gui/util/ThemeColors.h"

class QColor;
class QEvent;
class QFont;
class QWidget;

namespace QtRocket::Gui
{

class ExternalLauncher;

/// A read-only area of HTML text, a given number of rows high and scrolling vertically when the
/// text is longer, never horizontally (OpenRocket's DescriptionArea): the configuration
/// dialogs' component descriptions and notes. The text is shown in the area's font changed by
/// a number of points (one point smaller by default). A clicked link is reported
/// (linkActivated()) and then opened in the system's browser (URLUtil.openWebpage()) through the
/// launcher the area is given (setExternalLauncher(): GuiServices::externalLauncher(), O-M5-3);
/// an area without one only reports it. The users that have the services give it theirs (the
/// configuration dialogs' descriptions and notes, the simulation dialog's extensions and the
/// plot tab); the others show QtRocket's own texts, which have no links (the preferences'
/// General page, the file dialogs' descriptions, the About and License dialogs, whose addresses
/// are text that can be selected: the user's decision U-M5-7).
///
/// Its preferred height is OpenRocket's: the height of one line times the rows, plus what one
/// line has beyond its line height, plus 2 (and the frame).
///
/// The colours follow a palette change (between the light and the dark palette: the theme): a
/// transparent area's background is its palette's window colour again, and a text colour given
/// by its ThemeColors key is resolved again (OpenRocket's theme listeners). A colour given as a
/// QColor stays as it is.
///
/// Deviations from OpenRocket: a link into OpenRocket's jar (a "jar:" URL, which OpenRocket
/// copies to a temporary file first) has no counterpart; QtRocket's own texts have no links, the
/// About and License dialogs' included (OpenRocket's link to web pages and to the licences inside
/// its jar). setTextFont(null) (honour the display properties) is what the area does anyway.
class DescriptionArea : public QTextBrowser
{
    Q_OBJECT

public:
    /// The size change OpenRocket's constructors without a size use: one point smaller.
    static constexpr double kDefaultSize = -1.0;

    DescriptionArea(int rows, QWidget* parent);
    DescriptionArea(int rows, double size, QWidget* parent);
    DescriptionArea(const QString& text, int rows, QWidget* parent);
    DescriptionArea(const QString& text, int rows, double size, QWidget* parent);
    /// @p opaque false: the background is the window's (a JPanel's), not the text field's.
    DescriptionArea(const QString& text, int rows, double size, bool opaque, QWidget* parent);

    /// Shows the HTML text @p text (plain text is read as HTML too, as Java's text/html pane
    /// does), scrolled to the top (Java's setText(); QTextEdit::setText() guesses the format).
    void setDescription(const QString& text);

    /// The text last given to setDescription().
    [[nodiscard]] const QString& description() const noexcept { return m_text; }

    /// The size change of the text, in points.
    [[nodiscard]] double textSize() const noexcept { return m_size; }

    /// The font the text is shown in, before the size change (setTextFont()).
    void setTextFont(const QFont& font);

    /// The text colour and the background (setForeground(), setBackground()), fixed: the text
    /// colour no longer follows a key, the background no longer the window's.
    void setForegroundColor(const QColor& color);
    void setBackgroundColor(const QColor& color);

    /// The text colour of @p key (ThemeColors::color() of the area's palette), now and after every
    /// palette change.
    void setForegroundColor(ThemeColors::Key key);

    /// The key of the text colour, if setForegroundColor(ThemeColors::Key) gave it.
    [[nodiscard]] std::optional<ThemeColors::Key> foregroundColorKey() const noexcept
    {
        return m_foregroundKey;
    }

    /// The launcher a clicked link is opened with (borrowed: it must outlive the area), or null
    /// (the default) to leave it to the receivers of linkActivated().
    void setExternalLauncher(ExternalLauncher* launcher) noexcept { m_launcher = launcher; }
    [[nodiscard]] ExternalLauncher* externalLauncher() const noexcept { return m_launcher; }

    /// Scrolls back to the beginning of the text.
    void scrollToTop();

    /// The text browser's width, OpenRocket's height for the rows.
    [[nodiscard]] QSize sizeHint() const override;

Q_SIGNALS:
    /// A link of the text was clicked.
    void linkActivated(const QUrl& url);

protected:
    /// Resolves the colours that follow the palette again (see the class comment).
    void changeEvent(QEvent* event) override;

private:
    /// Sets the window's background (a transparent area) and the key's text colour, as far as
    /// they follow the palette.
    void applyPaletteColors();
    /// The height of @p rows rows in the current font (DescriptionArea's constructor).
    [[nodiscard]] int heightOfRows(int rows) const;
    /// The text's font: the area's with the size change.
    [[nodiscard]] QFont textFont() const;
    void                openLink(const QUrl& url);

    double            m_size;
    int               m_rows;
    QString           m_text;
    ExternalLauncher* m_launcher{nullptr};
    /// Whether the background is the window's (a transparent area, until setBackgroundColor()).
    bool m_windowBackground{false};
    /// The key of the text colour; nullopt for the palette's text or a fixed colour.
    std::optional<ThemeColors::Key> m_foregroundKey;
};

}  // namespace QtRocket::Gui

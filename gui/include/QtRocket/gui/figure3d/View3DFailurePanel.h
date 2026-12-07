#pragma once

#include <QColor>
#include <QObject>
#include <QString>
#include <QWidget>

class QLabel;

namespace QtRocket::Gui
{

/// What a window's 3D view shows in the scene's place when OpenGL cannot show it (OpenRocket's
/// RocketFigure3d.showGLInitFailureUI() and createGLFailurePanel(), RocketFigure3d.java:205-262;
/// the user's decision U-M6-7): two lines centred in the panel, the title "3D view unavailable"
/// ('RocketFigure3d.glInitFailed.title' verbatim, bold, 2 points larger than the label's font)
/// over the detail, the first sentence of 'RocketFigure3d.glInitFailed.detail' ("The OpenGL
/// context could not be initialized.") followed by the reason (setReason(): why the backend said
/// no or the surface failed, in English, as View3DAvailability::reason says), 16 pixels in from
/// the sides, 8 pixels between them (Java's GridBagLayout insets), on the view's background
/// colour (setBackgroundColor(): Java's fallback.setBackground(getBackgroundColor())).
///
/// The GUI area figure3d's View3D shows it (View3D's failure rules: an unavailable backend, no
/// surface, a surface that failed).
///
/// Deviations: Java's detail sends the user to the debug log ("Check the debug log for
/// details."), which QtRocket does not have; the reason, which Java writes to that log, is shown
/// instead (U-M6-7), and the detail wraps its words (a driver's log can be long; Java's label is
/// one line). The background follows the view's colour while the panel shows (Java's keeps the
/// colour of the panel's creation).
class View3DFailurePanel final : public QWidget
{
    Q_OBJECT

public:
    /// The space left and right of each line (Insets(.., 16, .., 16)).
    static constexpr int kSideInset = 16;
    /// The space below the title (Insets(0, 16, 8, 16)).
    static constexpr int kTitleGap = 8;
    /// How much larger the title's font is, in points (font.getSize2D() + 2.0f).
    static constexpr double kTitleFontIncrease = 2.0;

    /// The panel with no reason yet.
    explicit View3DFailurePanel(QWidget* parent);

    /// The title, "3D view unavailable" (RocketFigure3d.glInitFailed.title).
    [[nodiscard]] static QString titleText();
    /// The detail for @p reason: the first sentence of RocketFigure3d.glInitFailed.detail ("The
    /// OpenGL context could not be initialized."), then a space and @p reason when it is not empty.
    [[nodiscard]] static QString detailText(const QString& reason);

    /// The reason shown (detailText() of it in the detail).
    void                         setReason(const QString& reason);
    [[nodiscard]] const QString& reason() const noexcept { return m_reason; }

    /// The panel's background, @p color (the view's 3D background colour); an invalid colour gives
    /// the palette's own.
    void setBackgroundColor(const QColor& color);

    /// The title ("title") and the detail ("detail").
    [[nodiscard]] QLabel& titleLabel() const noexcept { return *m_title; }
    [[nodiscard]] QLabel& detailLabel() const noexcept { return *m_detail; }

private:
    QString m_reason;
    QLabel* m_title;
    QLabel* m_detail;
};

}  // namespace QtRocket::Gui

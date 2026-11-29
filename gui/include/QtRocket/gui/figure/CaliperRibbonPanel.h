#pragma once

#include <memory>

#include <QObject>
#include <QPointer>
#include <QSize>
#include <QString>
#include <QWidget>

#include "QtRocket/figure/CaliperMode.h"
#include "QtRocket/util/Signal.h"

class QAbstractButton;
class QColor;
class QEvent;
class QFont;
class QLabel;
class QLineEdit;
class QMenu;
class QPainter;
class QRadioButton;

namespace QtRocket::Gui
{

class CaliperManager;
class DoubleBinding;
class ThemedToggleButton;
class UnitSelector;

/// The calipers' controls in the design view's ribbon (OpenRocket's
/// RocketPanel.buildCaliperRibbonPanel(), RocketPanel.java:2454-2625, and its position popup,
/// showCaliperPositionPopup(), :2636-2672), shown while the calipers are on. The design view
/// (RocketPanel) puts it in the ribbon's cell 5, beside "Show CG/CP" and "Calipers".
///
/// Layout (MigLayout "ins 0, fill", "[][]para[]", "[][]"; objectNames are Java's fields):
/// - the first row: the radio button of the vertical calipers ("verticalRadio", selected at first:
///   the manager's mode) with its painted icon beside it ("verticalModeIcon": two upward
///   diamonds on stems, paintModeIcon()), the horizontal ones' ("horizontalRadio",
///   "horizontalModeIcon"), each pair sharing its tooltip (RocketPanel.radio.CaliperVertical.ttip,
///   ...Horizontal.ttip) and a click on an icon clicking its radio (the icon in a label of its own,
///   as Java's: FlatLaf replaces a radio's circle by an icon set on it), the icons with the hand
///   cursor; a paragraph gap; "Snap" ("snapToggle", a ThemedToggleButton with the SNAP icon,
///   RocketPanel.checkbox.CaliperSnap and its tooltip, on as the manager's snap at first), which
///   turns the drag's snapping on and off (CaliperManager::setSnapEnabled());
/// - the second row ("unitsDistPanel", "[]4[]para[]"): "Units:" (RocketPanel.lbl.CaliperUnits),
///   4 pixels, the unit selector of the current mode's distance (unitSelector(), "unitSelector":
///   the manager's, CaliperManager::setUnitSelector(), which gives it the other mode's binding at
///   every mode switch), a paragraph gap, then "distancePanel" ("[]2[]2[]2[]2[]"): the diamond
///   button of caliper 1 ("diamond1Btn"), the left arrow ("leftArrow"), the distance field
///   ("distanceField"), the right arrow ("rightArrow") and the diamond button of caliper 2
///   ("diamond2Btn").
/// The diamond buttons are their painted 18 x 18 diamond (paintDiamondIcon(): the caliper colour,
/// a border 80 darker in each channel, the number bold at 9 pixels in the diamond label colour; a
/// hovered one in the caliper colour brightened by 50, Java's rollover icon), with no border, no
/// background and the hand cursor, the tooltips RocketPanel.popup.CaliperDiamond1.ttip and
/// ...Diamond2.ttip; a click opens the caliper's position popup (showPositionPopup()). The distance
/// field is read-only, centred, bold, 6 columns wide (of the letter m, as JTextField's), its
/// background the caliper value background composited over the window colour
/// (ColorConversion::compositeColor()), its text in the caliper value foreground, inside a 1 pixel
/// rounded border in the caliper colour (LineBorder(colour, 1, true), painted: no style sheet)
/// and 1 x 4 pixels of padding. Its text is the current mode's distance in the selector's unit
/// without the unit (DoubleBinding::text(): "29.8"), refreshed when either distance or its unit
/// changes, at a unit's selection and at a mode switch; Java makes it with an en dash, replaced at
/// once by that text (RocketPanel.java:2584), as here. The colours are CaliperColors' of the
/// panel's palette, read again when the palette changes (Java's theme listener).
///
/// The position popup (positionPopup(), a QMenu "popup" whose content is one widget, "content", as
/// GroupedSearchPopup's; MigLayout "ins 6, fill", "[]4[grow]4[]4[]"), below the diamond button:
/// "Position:" (RocketPanel.popup.CaliperPosition), a spin box ("spinner") of a binding of its own
/// value, the caliper's position, in the unit selector's unit, every change of which moves the
/// caliper (CaliperManager::setCaliperPosition()), the unit selector of that binding, and a toggle
/// ("snapBtn": the SNAP_CLICK icon, RocketPanel.popup.CaliperSnapClick.ttip; on while snap mode is
/// for this caliper) whose click closes the popup and enters snap mode for the caliper, or leaves
/// it when it was on. A position that is not a number opens nothing.
///
/// The manager must outlive the panel's use of it (the design view makes it first); the panel
/// does nothing once it is gone.
///
/// Deviations from OpenRocket:
/// - The icons are painted at the screen's device pixel ratio (Java's are images of 16 x 16, 12 x
///   10 and 18 x 18 pixels, scaled on a HiDPI screen).
/// - The diamond buttons are the size of their diamond, 18 x 18 pixels (Java's borderless JButton
///   keeps the look and feel's button insets around its icon).
/// - The distance field follows a change at once (Java's listener updates it in a later turn of
///   the event loop, SwingUtilities.invokeLater()).
/// - The popup's toggle closes the popup before it enters or leaves snap mode (Java: after), so
///   that the design view's focus, which snap mode asks for, is not given back to the popup's
///   owner as it closes.
class CaliperRibbonPanel final : public QWidget
{
    Q_OBJECT

public:
    /// The mode icons' size (createCaliperDoubleDiamondIcon(): 16 x 16).
    static constexpr int kModeIconSize = 16;
    /// The arrows' size (createCaliperSingleArrowIcon(): 12 x 10).
    static constexpr QSize kArrowIconSize{12, 10};
    /// The diamond buttons' size (createCaliperDiamondIcon(): 18 x 18).
    static constexpr int kDiamondIconSize = 18;
    /// The diamonds' number: bold, 9 pixels (GUIUtil.createUIFont(BOLD, 9.0f, 0.0f)).
    static constexpr double kDiamondFontPixels = 9.0;
    /// What a diamond's border takes from each channel of its fill, at least 0.
    static constexpr int kDiamondBorderDecrement = 80;
    /// What a hovered diamond's fill adds to each channel of the caliper colour
    /// (ColorConversion::brightenColor()).
    static constexpr int kDiamondHoverIncrement = 50;
    /// The distance field's columns (JTextField's columns: widths of the letter m).
    static constexpr int kColumns = 6;
    /// The gap between "Units:" and the unit selector, and the popup's gaps.
    static constexpr int kUnitsGap = 4;
    /// The gaps between the diamonds, the arrows and the distance field.
    static constexpr int kDistanceGap = 2;
    /// MigLayout's paragraph gap ("para") and its related gap (between cells).
    static constexpr int kParagraphGap = 12;
    static constexpr int kRelatedGap   = 6;
    /// The popup's insets ("ins 6").
    static constexpr int kPopupInset = 6;

    /// The controls of @p calipers (which must outlive the panel's use of it), in @p parent; the
    /// unit selector made here becomes the manager's (CaliperManager::setUnitSelector()).
    CaliperRibbonPanel(CaliperManager& calipers, QWidget* parent);
    ~CaliperRibbonPanel() override;
    CaliperRibbonPanel(const CaliperRibbonPanel&)            = delete;
    CaliperRibbonPanel& operator=(const CaliperRibbonPanel&) = delete;
    CaliperRibbonPanel(CaliperRibbonPanel&&)                 = delete;
    CaliperRibbonPanel& operator=(CaliperRibbonPanel&&)      = delete;

    [[nodiscard]] QRadioButton& verticalRadio() const noexcept { return *m_verticalRadio; }
    [[nodiscard]] QRadioButton& horizontalRadio() const noexcept { return *m_horizontalRadio; }
    [[nodiscard]] QLabel&       verticalModeIcon() const noexcept { return *m_verticalModeIcon; }
    [[nodiscard]] QLabel& horizontalModeIcon() const noexcept { return *m_horizontalModeIcon; }
    [[nodiscard]] ThemedToggleButton& snapToggle() const noexcept { return *m_snapToggle; }
    [[nodiscard]] UnitSelector&       unitSelector() const noexcept { return *m_unitSelector; }
    /// The diamond button of caliper @p caliperNumber (1 or 2).
    /// @throws BugError for another number
    [[nodiscard]] QAbstractButton& diamondButton(int caliperNumber) const;
    [[nodiscard]] QLabel&          leftArrow() const noexcept { return *m_leftArrow; }
    [[nodiscard]] QLabel&          rightArrow() const noexcept { return *m_rightArrow; }
    [[nodiscard]] QLineEdit&       distanceField() const noexcept { return *m_distanceField; }

    /// Opens the position popup of caliper @p caliperNumber (1 or 2) below its diamond button
    /// (showCaliperPositionPopup(); see the class comment), closing one that is open; nothing when
    /// its position is not a number or the manager is gone.
    /// @throws BugError for another number
    void showPositionPopup(int caliperNumber);
    /// The position popup while it is open; null otherwise.
    [[nodiscard]] QMenu* positionPopup() const noexcept;

    /// Paints the icon of the calipers of @p mode (VERTICAL: two upward diamonds on stems at x 4
    /// and 11; otherwise two leftward ones at y 4 and 11) in a 16 x 16 square in @p color, as
    /// createCaliperDoubleDiamondIcon(): antialiased, the stems 1.5 pixels wide.
    static void paintModeIcon(QPainter& painter, CaliperMode mode, const QColor& color);
    /// Paints the arrow of the distance (left or right) in a 12 x 10 rectangle in @p color, as
    /// createCaliperSingleArrowIcon(): antialiased, the shaft 1.5 pixels wide.
    static void paintArrowIcon(QPainter& painter, bool left, const QColor& color);
    /// Paints the diamond of a caliper's button in an 18 x 18 square, as
    /// createCaliperDiamondIcon(): filled in @p color, its outline in diamondBorderColor(@p color),
    /// @p number centred in
    /// @p labelColor in @p font (diamondFont()) at Java's integer position, measured on the
    /// painter's device.
    static void paintDiamondIcon(QPainter& painter, const QString& number, const QColor& color,
                                 const QColor& labelColor, const QFont& font);
    /// The border of a diamond of @p color: 80 less in each channel, at least 0, opaque.
    [[nodiscard]] static QColor diamondBorderColor(const QColor& color);
    /// The font of a diamond's number: @p uiFont bold at 9 pixels.
    [[nodiscard]] static QFont diamondFont(const QFont& uiFont);

    /// The clicks on the mode icons.
    bool eventFilter(QObject* watched, QEvent* event) override;

protected:
    /// A new palette or device pixel ratio: the colours and the icons again.
    bool event(QEvent* event) override;

private:
    /// Makes the first row (the mode radios and Snap) and the second (units and distance) of
    /// @p calipers' controls.
    void makeModeRow(QWidget& row, const CaliperManager& calipers);
    void makeUnitsRow(QWidget& row, const CaliperManager& calipers);
    /// The icons and the distance field's colours for the palette now.
    void refreshColors();
    /// The distance field's text: the current mode's distance in its unit.
    void refreshDistance();
    /// The radios to the manager's mode.
    void refreshMode();
    /// The click of the popup's toggle of caliper @p caliperNumber, @p checked its new state.
    void snapClicked(int caliperNumber, bool checked);

    QPointer<CaliperManager> m_calipers;
    /// The two distances, kept for the connections below.
    std::shared_ptr<DoubleBinding> m_verticalDistance;
    std::shared_ptr<DoubleBinding> m_horizontalDistance;
    /// The open popup's binding (kept until the next popup: its last commit may come as it
    /// closes).
    std::shared_ptr<DoubleBinding> m_popupPosition;

    QRadioButton*       m_verticalRadio{nullptr};
    QRadioButton*       m_horizontalRadio{nullptr};
    QLabel*             m_verticalModeIcon{nullptr};
    QLabel*             m_horizontalModeIcon{nullptr};
    ThemedToggleButton* m_snapToggle{nullptr};
    UnitSelector*       m_unitSelector{nullptr};
    QAbstractButton*    m_diamond1{nullptr};
    QAbstractButton*    m_diamond2{nullptr};
    QLabel*             m_leftArrow{nullptr};
    QLabel*             m_rightArrow{nullptr};
    QLineEdit*          m_distanceField{nullptr};
    QPointer<QMenu>     m_popup;
    /// The mode icon pressed, until its release (Java's mouseClicked: a press and a release on
    /// it).
    QPointer<QLabel> m_pressedIcon;

    Signal<>::ScopedConnection m_verticalConnection;
    Signal<>::ScopedConnection m_horizontalConnection;
    Signal<>::ScopedConnection m_popupConnection;
};

}  // namespace QtRocket::Gui

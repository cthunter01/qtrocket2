#include "QtRocket/gui/figure/CaliperRibbonPanel.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <memory>

#include <QAbstractButton>
#include <QButtonGroup>
#include <QChar>
#include <QColor>
#include <QEvent>
#include <QFont>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QMargins>
#include <QMenu>
#include <QMouseEvent>
#include <QObject>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QPen>
#include <QPixmap>
#include <QPoint>
#include <QPointF>
#include <QPolygon>
#include <QRadioButton>
#include <QRect>
#include <QRectF>
#include <QSize>
#include <QSizeF>
#include <QString>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWidget>
#include <QWidgetAction>
#include <Qt>
#include <QtTypes>

#include "CaliperPaintSupport.h"
#include "QtRocket/figure/CaliperMode.h"
#include "QtRocket/gui/binding/DoubleBinding.h"
#include "QtRocket/gui/figure/CaliperManager.h"
#include "QtRocket/gui/util/CaliperColors.h"
#include "QtRocket/gui/util/ColorConversion.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/Icons.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/ThemeColors.h"
#include "QtRocket/gui/widgets/ThemedToggleButton.h"
#include "QtRocket/gui/widgets/UnitSelector.h"
#include "QtRocket/gui/widgets/UnitSpinBox.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Signal.h"

namespace QtRocket::Gui
{

namespace
{

/// The context of the panel's reports (Guard).
[[nodiscard]] QString guardContext()
{
    return QStringLiteral("Calipers");
}

/// The mode icons' diamond (createCaliperDoubleDiamondIcon(): head, hw, stemTop, stemBot).
constexpr int kModeHead    = 3;
constexpr int kModeHalf    = 3;
constexpr int kModeStemBot = CaliperRibbonPanel::kModeIconSize - 2;
/// The two calipers of a mode icon, at these coordinates.
constexpr std::array kModeCalipers{4, 11};
/// The icons' line width (BasicStroke(1.5f)).
constexpr double kIconStroke = 1.5;
/// The arrows' head (createCaliperSingleArrowIcon()).
constexpr int kArrowHead = 5;

/// The distance field's border (LineBorder(colour, 1, true)) and its padding (EmptyBorder(1, 4, 1,
/// 4)).
constexpr int kFieldBorder  = 1;
constexpr int kFieldPadTop  = 1;
constexpr int kFieldPadLeft = 4;
/// QLineEdit's own margin on each side of its text (QLineEditPrivate::horizontalMargin).
constexpr int kLineEditMargin = 2;
/// The rounded border's arcs: the outer one of the border's thickness, the inner one a fifth of
/// it (LineBorder.paintBorder()); Qt's radii are half Java's arcs.
constexpr double kOuterArc = 1.0;
constexpr double kInnerArc = 0.2;

/// Java's int polygon of three points.
[[nodiscard]] QPolygon triangle(std::array<int, 3> xs, std::array<int, 3> ys)
{
    return QPolygon{{QPoint(xs[0], ys[0]), QPoint(xs[1], ys[1]), QPoint(xs[2], ys[2])}};
}

/// Graphics2D.fillPolygon() of @p polygon in the painter's brush, no outline.
void fillPolygon(QPainter& painter, const QPolygon& polygon)
{
    painter.drawPolygon(polygon);
}

/// The pen of the icons' lines (BasicStroke(1.5f): square caps, mitre joins).
[[nodiscard]] QPen iconPen(const QColor& color)
{
    return {color, kIconStroke, Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin};
}

/// An icon image of @p size logical pixels at @p devicePixelRatio, transparent, painted by
/// @p paint (Java's BufferedImage of TYPE_INT_ARGB).
[[nodiscard]] QPixmap iconPixmap(QSize size, qreal devicePixelRatio,
                                 const std::function<void(QPainter&)>& paint)
{
    QPixmap pixmap((QSizeF(size) * devicePixelRatio).toSize());
    pixmap.setDevicePixelRatio(devicePixelRatio);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    paint(painter);
    return pixmap;
}

/// The distance field (Java's JTextField of an en dash and 6 columns, not editable, opaque,
/// centred, bold, with a compound border of a 1 pixel rounded line and 1 x 4 pixels of padding).
class CaliperDistanceField final : public QLineEdit
{
public:
    explicit CaliperDistanceField(QWidget* parent) : QLineEdit(QStringLiteral("\u2013"), parent)
    {
        setReadOnly(true);
        setFrame(false);
        setAlignment(Qt::AlignCenter);
        setTextMargins(kFieldBorder + kFieldPadLeft, kFieldBorder + kFieldPadTop,
                       kFieldBorder + kFieldPadLeft, kFieldBorder + kFieldPadTop);
        // distanceField.getFont().deriveFont(Font.BOLD): only the weight is the field's own.
        QFont bold;
        bold.setBold(true);
        setFont(bold);
        // setOpaque(true): the background is filled before the text.
        setAutoFillBackground(true);
    }

    /// The border's colour (the caliper colour).
    void setBorderColor(const QColor& color)
    {
        m_borderColor = color;
        update();
    }

    /// kColumns widths of the letter m and the insets (JTextField.getPreferredSize() with
    /// columns), as tall as Qt's line edit.
    [[nodiscard]] QSize sizeHint() const override
    {
        QSize          hint    = QLineEdit::sizeHint();
        const QMargins margins = textMargins();
        hint.setWidth(
            (CaliperRibbonPanel::kColumns * fontMetrics().horizontalAdvance(QLatin1Char('m'))) +
            margins.left() + margins.right() + (2 * kLineEditMargin));
        return hint;
    }
    [[nodiscard]] QSize minimumSizeHint() const override { return sizeHint(); }

protected:
    void paintEvent(QPaintEvent* event) override
    {
        QLineEdit::paintEvent(event);
        // LineBorder.paintBorder() with rounded corners: the ring between the outer rounded
        // rectangle and the inner one, filled even-odd.
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const QRectF outer(rect());
        QPainterPath border;
        border.setFillRule(Qt::OddEvenFill);
        border.addRoundedRect(outer, kOuterArc / 2, kOuterArc / 2);
        border.addRoundedRect(
            outer.adjusted(kFieldBorder, kFieldBorder, -kFieldBorder, -kFieldBorder), kInnerArc / 2,
            kInnerArc / 2);
        painter.fillPath(border, m_borderColor);
    }

private:
    QColor m_borderColor;
};

/// A diamond button (Java's JButton with the diamond as its icon and its rollover icon, no border
/// painted, no content area, no focus painted, no margin, the hand cursor): its icon alone, the
/// icon's Active pixmap while the mouse is over it.
class CaliperDiamondButton final : public QAbstractButton
{
public:
    explicit CaliperDiamondButton(QWidget* parent) : QAbstractButton(parent)
    {
        setAttribute(Qt::WA_Hover);
        setCursor(Qt::PointingHandCursor);
        setIconSize(
            QSize(CaliperRibbonPanel::kDiamondIconSize, CaliperRibbonPanel::kDiamondIconSize));
    }

    [[nodiscard]] QSize sizeHint() const override { return iconSize(); }
    [[nodiscard]] QSize minimumSizeHint() const override { return iconSize(); }

protected:
    void paintEvent(QPaintEvent* /*event*/) override
    {
        QPainter painter(this);
        icon().paint(&painter, rect(), Qt::AlignCenter,
                     underMouse() ? QIcon::Active : QIcon::Normal);
    }

    bool event(QEvent* event) override
    {
        if (event->type() == QEvent::HoverEnter || event->type() == QEvent::HoverLeave)
        {
            update();
        }
        return QAbstractButton::event(event);
    }
};

}  // namespace

CaliperRibbonPanel::CaliperRibbonPanel(CaliperManager& calipers, QWidget* parent)
  : QWidget(parent),
    m_calipers(&calipers),
    m_verticalDistance(calipers.distanceBinding(CaliperMode::VERTICAL)),
    m_horizontalDistance(calipers.distanceBinding(CaliperMode::HORIZONTAL))
{
    setObjectName(QStringLiteral("caliperRibbonPanel"));
    // MigLayout("ins 0, fill", "[][]para[]", "[][]"); the panel is not opaque.
    auto* layout = makeChild<QVBoxLayout>(this);
    layout->setContentsMargins(0, 0, 0, 0);
    auto* modeRow = makeChild<QWidget>(this);
    makeModeRow(*modeRow, calipers);
    layout->addWidget(modeRow, 0, Qt::AlignLeft);
    // Units + distance in one dedicated panel spanning cols 1-2 in row 1
    auto* unitsDistPanel = makeChild<QWidget>(this);
    unitsDistPanel->setObjectName(QStringLiteral("unitsDistPanel"));
    makeUnitsRow(*unitsDistPanel, calipers);
    layout->addWidget(unitsDistPanel, 0, Qt::AlignLeft);

    // Live distance update: either distance, a unit chosen, a mode switch (setupDistanceListener
    // and the selector's item listener).
    m_verticalConnection = m_verticalDistance->addChangeListener(
        guarded([this] { refreshDistance(); }, guardContext()));
    m_horizontalConnection = m_horizontalDistance->addChangeListener(
        guarded([this] { refreshDistance(); }, guardContext()));
    connect(m_unitSelector, &UnitSelector::unitSelected, this,
            guarded([this] { refreshDistance(); }, guardContext()));
    connect(&calipers, &CaliperManager::changed, this,
            guarded(
                [this] {
                    refreshMode();
                    refreshDistance();
                },
                guardContext()));

    calipers.setUnitSelector(m_unitSelector);
    refreshColors();
    refreshDistance();
}

CaliperRibbonPanel::~CaliperRibbonPanel() = default;

void CaliperRibbonPanel::makeModeRow(QWidget& row, const CaliperManager& calipers)
{
    auto* layout = makeChild<QHBoxLayout>(&row);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(kRelatedGap);

    // Mode radio buttons (vertical / horizontal), each with its icon in a label of its own.
    auto* modeGroup      = makeChild<QButtonGroup>(this);
    m_verticalRadio      = makeChild<QRadioButton>(&row);
    m_horizontalRadio    = makeChild<QRadioButton>(&row);
    m_verticalModeIcon   = makeChild<QLabel>(&row);
    m_horizontalModeIcon = makeChild<QLabel>(&row);
    m_verticalRadio->setObjectName(QStringLiteral("verticalRadio"));
    m_horizontalRadio->setObjectName(QStringLiteral("horizontalRadio"));
    m_verticalModeIcon->setObjectName(QStringLiteral("verticalModeIcon"));
    m_horizontalModeIcon->setObjectName(QStringLiteral("horizontalModeIcon"));
    //: RocketPanel.radio.CaliperVertical.ttip
    const QString verticalTip = tr("Vertical calipers, measures horizontal distances");
    //: RocketPanel.radio.CaliperHorizontal.ttip
    const QString horizontalTip = tr("Horizontal calipers, measures vertical distances");
    m_verticalRadio->setToolTip(verticalTip);
    m_horizontalRadio->setToolTip(horizontalTip);
    m_verticalModeIcon->setToolTip(verticalTip);
    m_horizontalModeIcon->setToolTip(horizontalTip);
    m_verticalModeIcon->setCursor(Qt::PointingHandCursor);
    m_horizontalModeIcon->setCursor(Qt::PointingHandCursor);
    m_verticalModeIcon->installEventFilter(this);
    m_horizontalModeIcon->installEventFilter(this);
    modeGroup->addButton(m_verticalRadio);
    modeGroup->addButton(m_horizontalRadio);
    m_verticalRadio->setChecked(calipers.mode() == CaliperMode::VERTICAL);
    m_horizontalRadio->setChecked(calipers.mode() == CaliperMode::HORIZONTAL);
    // "cell 0 0, split 2", "cell 1 0, split 2": the related gaps.
    layout->addWidget(m_verticalRadio);
    layout->addWidget(m_verticalModeIcon);
    layout->addWidget(m_horizontalRadio);
    layout->addWidget(m_horizontalModeIcon);
    // Mode button listeners
    connect(m_verticalRadio, &QRadioButton::toggled, this,
            guarded(
                [this](bool checked) {
                    if (CaliperManager* manager = m_calipers.data(); checked && manager != nullptr)
                    {
                        manager->setMode(CaliperMode::VERTICAL);
                        refreshDistance();
                    }
                },
                guardContext()));
    connect(m_horizontalRadio, &QRadioButton::toggled, this,
            guarded(
                [this](bool checked) {
                    if (CaliperManager* manager = m_calipers.data(); checked && manager != nullptr)
                    {
                        manager->setMode(CaliperMode::HORIZONTAL);
                        refreshDistance();
                    }
                },
                guardContext()));

    // Snap toggle button ("[]para[]": the paragraph gap before it).
    layout->addSpacing(kParagraphGap - kRelatedGap);
    //: RocketPanel.checkbox.CaliperSnap
    m_snapToggle = makeChild<ThemedToggleButton>(&row, tr("Snap"), Icons::icon(Icons::Id::SNAP));
    m_snapToggle->setObjectName(QStringLiteral("snapToggle"));
    //: RocketPanel.checkbox.CaliperSnap.ttip
    m_snapToggle->setToolTip(tr("Enable snapping to rocket geometry when dragging caliper lines."));
    m_snapToggle->setChecked(calipers.isSnapEnabled());
    connect(m_snapToggle, &QAbstractButton::toggled, this,
            guarded(
                [this](bool checked) {
                    if (CaliperManager* manager = m_calipers.data(); manager != nullptr)
                    {
                        manager->setSnapEnabled(checked);
                    }
                },
                guardContext()));
    layout->addWidget(m_snapToggle);
}

void CaliperRibbonPanel::makeUnitsRow(QWidget& row, const CaliperManager& calipers)
{
    // MigLayout("ins 0", "[]4[]para[]", "").
    auto* layout = makeChild<QHBoxLayout>(&row);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    //: RocketPanel.lbl.CaliperUnits
    layout->addWidget(makeChild<QLabel>(&row, tr("Units:")));
    layout->addSpacing(kUnitsGap);
    m_unitSelector = makeChild<UnitSelector>(&row, calipers.currentDistanceBinding());
    m_unitSelector->setObjectName(QStringLiteral("unitSelector"));
    layout->addWidget(m_unitSelector);
    layout->addSpacing(kParagraphGap);

    // MigLayout("ins 0", "[]2[]2[]2[]2[]", "").
    auto* distancePanel = makeChild<QWidget>(&row);
    distancePanel->setObjectName(QStringLiteral("distancePanel"));
    auto* distanceLayout = makeChild<QHBoxLayout>(distancePanel);
    distanceLayout->setContentsMargins(0, 0, 0, 0);
    distanceLayout->setSpacing(kDistanceGap);
    m_distanceField = makeChild<CaliperDistanceField>(distancePanel);
    m_distanceField->setObjectName(QStringLiteral("distanceField"));

    m_diamond1 = makeChild<CaliperDiamondButton>(distancePanel);
    m_diamond1->setObjectName(QStringLiteral("diamond1Btn"));
    //: RocketPanel.popup.CaliperDiamond1.ttip
    m_diamond1->setToolTip(tr("Click to view/edit caliper 1 position"));
    connect(m_diamond1, &QAbstractButton::clicked, this,
            guarded([this] { showPositionPopup(1); }, guardContext()));
    m_diamond2 = makeChild<CaliperDiamondButton>(distancePanel);
    m_diamond2->setObjectName(QStringLiteral("diamond2Btn"));
    //: RocketPanel.popup.CaliperDiamond2.ttip
    m_diamond2->setToolTip(tr("Click to view/edit caliper 2 position"));
    connect(m_diamond2, &QAbstractButton::clicked, this,
            guarded([this] { showPositionPopup(2); }, guardContext()));

    m_leftArrow = makeChild<QLabel>(distancePanel);
    m_leftArrow->setObjectName(QStringLiteral("leftArrow"));
    m_rightArrow = makeChild<QLabel>(distancePanel);
    m_rightArrow->setObjectName(QStringLiteral("rightArrow"));
    distanceLayout->addWidget(m_diamond1);
    distanceLayout->addWidget(m_leftArrow);
    distanceLayout->addWidget(m_distanceField);
    distanceLayout->addWidget(m_rightArrow);
    distanceLayout->addWidget(m_diamond2);
    layout->addWidget(distancePanel);
}

QAbstractButton& CaliperRibbonPanel::diamondButton(int caliperNumber) const
{
    if (caliperNumber != 1 && caliperNumber != 2)
    {
        bug("CaliperRibbonPanel: the caliper number must be 1 or 2");
    }
    return caliperNumber == 1 ? *m_diamond1 : *m_diamond2;
}

void CaliperRibbonPanel::showPositionPopup(int caliperNumber)
{
    const QAbstractButton& source   = diamondButton(caliperNumber);
    const CaliperManager*  calipers = m_calipers.data();
    if (calipers == nullptr)
    {
        return;
    }
    const double currentPos = calipers->caliperPosition(caliperNumber);
    if (std::isnan(currentPos))
    {
        return;
    }
    if (QMenu* open = m_popup.data(); open != nullptr)
    {
        open->hide();
    }

    // The position in a model of its own, in the selector's unit; every change moves the caliper.
    m_popupConnection = Signal<>::ScopedConnection();
    m_popupPosition   = std::make_shared<DoubleBinding>(currentPos, unitGroup(UnitGroupId::LENGTH));
    m_popupPosition->setCurrentUnit(m_unitSelector->getSelectedUnit());
    const DoubleBinding* const positionModel = m_popupPosition.get();
    m_popupConnection                        = m_popupPosition->addChangeListener(guarded(
        [this, caliperNumber, positionModel] {
            if (CaliperManager* manager = m_calipers.data(); manager != nullptr)
            {
                manager->setCaliperPosition(caliperNumber, positionModel->value());
            }
        },
        guardContext()));

    auto* popup = makeChild<QMenu>(this);
    popup->setObjectName(QStringLiteral("popup"));
    // MigLayout("ins 6, fill", "[]4[grow]4[]4[]", "[]").
    auto* content = makeChild<QWidget>(popup);
    content->setObjectName(QStringLiteral("content"));
    auto* layout = makeChild<QHBoxLayout>(content);
    layout->setContentsMargins(kPopupInset, kPopupInset, kPopupInset, kPopupInset);
    layout->setSpacing(kUnitsGap);
    //: RocketPanel.popup.CaliperPosition
    layout->addWidget(makeChild<QLabel>(content, tr("Position:")));
    auto* spinner = makeChild<UnitSpinBox>(content, m_popupPosition);
    spinner->setObjectName(QStringLiteral("spinner"));
    layout->addWidget(spinner, 1);
    layout->addWidget(makeChild<UnitSelector>(content, m_popupPosition));
    auto* snapBtn = makeChild<QToolButton>(content);
    snapBtn->setObjectName(QStringLiteral("snapBtn"));
    snapBtn->setCheckable(true);
    snapBtn->setIcon(Icons::icon(Icons::Id::SNAP_CLICK));
    //: RocketPanel.popup.CaliperSnapClick.ttip
    snapBtn->setToolTip(tr("Click to snap this caliper to a geometry feature (Escape to cancel)"));
    snapBtn->setChecked(calipers->isSnapModeActive() &&
                        calipers->activeSnapCaliper() == caliperNumber);
    connect(snapBtn, &QAbstractButton::clicked, this,
            guarded([this, caliperNumber](bool checked) { snapClicked(caliperNumber, checked); },
                    guardContext()));
    layout->addWidget(snapBtn);
    auto* action = makeChild<QWidgetAction>(popup);
    action->setDefaultWidget(content);
    popup->addAction(action);
    // A popup is made for each showing (Java's new JPopupMenu); it goes once hidden.
    connect(popup, &QMenu::aboutToHide, popup, &QObject::deleteLater);
    m_popup = popup;
    // popup.show(source, 0, source.getHeight())
    popup->popup(source.mapToGlobal(QPoint(0, source.height())));
}

QMenu* CaliperRibbonPanel::positionPopup() const noexcept
{
    QMenu* popup = m_popup.data();
    return popup != nullptr && popup->isVisible() ? popup : nullptr;
}

void CaliperRibbonPanel::snapClicked(int caliperNumber, bool checked)
{
    // Deviation: the popup closes first (class comment).
    if (QMenu* popup = m_popup.data(); popup != nullptr)
    {
        popup->hide();
    }
    CaliperManager* calipers = m_calipers.data();
    if (calipers == nullptr)
    {
        return;
    }
    if (checked)
    {
        calipers->enterSnapMode(caliperNumber);
    }
    else
    {
        calipers->exitSnapMode();
    }
}

void CaliperRibbonPanel::refreshColors()
{
    // GUIUtil.getUITheme()'s caliper colours, of the panel's palette.
    const QPalette&          colours = palette();
    const ThemeColors::Theme theme   = ThemeColors::theme(colours);
    const QColor caliperColor        = CaliperColors::color(CaliperColors::Key::CALIPER, colours);
    const QColor valueBg    = CaliperColors::color(CaliperColors::Key::VALUE_BACKGROUND, colours);
    const QColor valueFg    = CaliperColors::color(CaliperColors::Key::VALUE_FOREGROUND, colours);
    const QColor labelColor = CaliperColors::diamondLabelColor(theme);
    const QColor caliperHoverColor =
        ColorConversion::brightenColor(caliperColor, kDiamondHoverIncrement);
    const qreal ratio = devicePixelRatioF();

    const QSize modeSize(kModeIconSize, kModeIconSize);
    m_verticalModeIcon->setPixmap(iconPixmap(modeSize, ratio, [&caliperColor](QPainter& painter) {
        paintModeIcon(painter, CaliperMode::VERTICAL, caliperColor);
    }));
    m_horizontalModeIcon->setPixmap(iconPixmap(modeSize, ratio, [&caliperColor](QPainter& painter) {
        paintModeIcon(painter, CaliperMode::HORIZONTAL, caliperColor);
    }));
    m_leftArrow->setPixmap(iconPixmap(kArrowIconSize, ratio, [&caliperColor](QPainter& painter) {
        paintArrowIcon(painter, true, caliperColor);
    }));
    m_rightArrow->setPixmap(iconPixmap(kArrowIconSize, ratio, [&caliperColor](QPainter& painter) {
        paintArrowIcon(painter, false, caliperColor);
    }));

    const QFont numberFont = diamondFont(font());
    const QSize diamondSize(kDiamondIconSize, kDiamondIconSize);
    const auto  diamondIcon = [&](const QString& number) {
        QIcon icon;
        icon.addPixmap(iconPixmap(diamondSize, ratio,
                                  [&](QPainter& painter) {
                                      paintDiamondIcon(painter, number, caliperColor, labelColor,
                                                       numberFont);
                                  }),
                       QIcon::Normal);
        icon.addPixmap(iconPixmap(diamondSize, ratio,
                                  [&](QPainter& painter) {
                                      paintDiamondIcon(painter, number, caliperHoverColor,
                                                       labelColor, numberFont);
                                  }),
                       QIcon::Active);
        return icon;
    };
    m_diamond1->setIcon(diamondIcon(QStringLiteral("1")));
    m_diamond2->setIcon(diamondIcon(QStringLiteral("2")));

    // The field: an opaque background (compositeColor(valueBg, Panel.background)), its text and
    // its border.
    QPalette     fieldColours = m_distanceField->palette();
    const QColor background =
        ColorConversion::compositeColor(valueBg, colours.color(QPalette::Window));
    fieldColours.setColor(QPalette::Base, background);
    fieldColours.setColor(QPalette::Window, background);
    fieldColours.setColor(QPalette::Text, valueFg);
    m_distanceField->setPalette(fieldColours);
    if (auto* field = dynamic_cast<CaliperDistanceField*>(m_distanceField); field != nullptr)
    {
        field->setBorderColor(caliperColor);
    }
}

void CaliperRibbonPanel::refreshDistance()
{
    const CaliperManager* calipers = m_calipers.data();
    if (calipers == nullptr)
    {
        return;
    }
    // distanceField.setText(m.getCurrentUnit().toString(m.getValue()))
    const DoubleBinding& distance = *calipers->currentDistanceBinding();
    m_distanceField->setText(QtStrings::fromUtf8(distance.text()));
}

void CaliperRibbonPanel::refreshMode()
{
    const CaliperManager* calipers = m_calipers.data();
    if (calipers == nullptr)
    {
        return;
    }
    m_verticalRadio->setChecked(calipers->mode() == CaliperMode::VERTICAL);
    m_horizontalRadio->setChecked(calipers->mode() == CaliperMode::HORIZONTAL);
}

bool CaliperRibbonPanel::event(QEvent* event)
{
    const bool result = QWidget::event(event);
    if ((event->type() == QEvent::PaletteChange ||
         event->type() == QEvent::DevicePixelRatioChange) &&
        m_distanceField != nullptr)
    {
        // Java's theme listener (caliperThemeChangeListener): the icons and the colours again.
        Guard::run([this] { refreshColors(); }, guardContext());
    }
    return result;
}

bool CaliperRibbonPanel::eventFilter(QObject* watched, QEvent* event)
{
    auto* const icon = qobject_cast<QLabel*>(watched);
    if (icon == nullptr || (icon != m_verticalModeIcon && icon != m_horizontalModeIcon))
    {
        return QWidget::eventFilter(watched, event);
    }
    // Java's mouseClicked() of the icon: the radio's doClick().
    if (event->type() == QEvent::MouseButtonPress)
    {
        m_pressedIcon = icon;
        event->accept();
        return true;
    }
    if (event->type() == QEvent::MouseButtonRelease)
    {
        const auto* mouse = dynamic_cast<const QMouseEvent*>(event);
        const bool  click = m_pressedIcon == icon && mouse != nullptr &&
                            icon->rect().contains(mouse->position().toPoint());
        m_pressedIcon     = nullptr;
        if (click)
        {
            QRadioButton* radio = icon == m_verticalModeIcon ? m_verticalRadio : m_horizontalRadio;
            Guard::run([radio] { radio->click(); }, guardContext());
        }
        event->accept();
        return true;
    }
    return QWidget::eventFilter(watched, event);
}

void CaliperRibbonPanel::paintModeIcon(QPainter& painter, CaliperMode mode, const QColor& color)
{
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setBrush(color);
    for (const int c : kModeCalipers)
    {
        painter.setPen(iconPen(color));
        if (mode == CaliperMode::VERTICAL)
        {
            // Two upward calipers side by side at x=4 and x=11
            painter.drawLine(QPointF(c - 1, kModeHead), QPointF(c - 1, kModeStemBot));
            painter.setPen(Qt::NoPen);
            fillPolygon(painter,
                        triangle({c - kModeHalf - 1, c, c}, {kModeHead, 0, kModeHead * 2}));
            fillPolygon(painter,
                        triangle({c - 1, c + kModeHalf, c - 1}, {0, kModeHead, kModeHead * 2}));
        }
        else
        {
            // Two leftward calipers stacked at y=4 and y=11
            painter.drawLine(QPointF(kModeHead, c - 1), QPointF(kModeStemBot, c - 1));
            painter.setPen(Qt::NoPen);
            fillPolygon(painter,
                        triangle({kModeHead, 0, kModeHead * 2}, {c - kModeHalf - 1, c, c}));
            fillPolygon(painter,
                        triangle({0, kModeHead, kModeHead * 2}, {c - 1, c + kModeHalf, c - 1}));
        }
    }
    painter.restore();
}

void CaliperRibbonPanel::paintArrowIcon(QPainter& painter, bool left, const QColor& color)
{
    const int width = kArrowIconSize.width();
    const int cy    = kArrowIconSize.height() / 2;
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(iconPen(color));
    painter.setBrush(color);
    if (left)
    {
        painter.drawLine(QPointF(kArrowHead, cy), QPointF(width - 1, cy));
        painter.setPen(Qt::NoPen);
        fillPolygon(painter,
                    triangle({kArrowHead, 0, kArrowHead}, {cy + 1, cy + 1, cy + 1 - kArrowHead}));
        fillPolygon(painter, triangle({kArrowHead, 0, kArrowHead}, {cy + kArrowHead, cy, cy}));
    }
    else
    {
        painter.drawLine(QPointF(0, cy), QPointF(width - kArrowHead, cy));
        painter.setPen(Qt::NoPen);
        fillPolygon(painter, triangle({width - kArrowHead, width, width - kArrowHead},
                                      {cy + 1, cy + 1, cy + 1 - kArrowHead}));
        fillPolygon(painter, triangle({width - kArrowHead, width, width - kArrowHead},
                                      {cy + kArrowHead, cy, cy}));
    }
    painter.restore();
}

void CaliperRibbonPanel::paintDiamondIcon(QPainter& painter, const QString& number,
                                          const QColor& color, const QColor& labelColor,
                                          const QFont& font)
{
    const int      size = kDiamondIconSize;
    const int      half = size / 2;
    const QPolygon diamond{
        {QPoint(half, 0), QPoint(size - 1, half), QPoint(half, size - 1), QPoint(0, half)}};
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(color);
    painter.drawPolygon(diamond);
    // g2.drawPolygon() with the default stroke (1 pixel, square caps, mitre joins).
    painter.setPen(
        QPen(diamondBorderColor(color), 1.0, Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin));
    painter.setBrush(Qt::NoBrush);
    painter.drawPolygon(diamond);
    painter.setFont(font);
    const QFontMetrics metrics(font, painter.device());
    const int          tx = (size - metrics.horizontalAdvance(number)) / 2;
    const int          ty = half + (metrics.ascent() / 2) - 1;
    painter.setPen(labelColor);
    painter.drawText(QPoint(tx, ty), number);
    painter.restore();
}

QColor CaliperRibbonPanel::diamondBorderColor(const QColor& color)
{
    return {std::max(0, color.red() - kDiamondBorderDecrement),
            std::max(0, color.green() - kDiamondBorderDecrement),
            std::max(0, color.blue() - kDiamondBorderDecrement)};
}

QFont CaliperRibbonPanel::diamondFont(const QFont& uiFont)
{
    return Detail::caliperFont(uiFont, kDiamondFontPixels, true);
}

}  // namespace QtRocket::Gui

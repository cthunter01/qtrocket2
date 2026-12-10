#include "QtRocket/gui/figure/RocketPanel.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <numbers>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QEvent>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QImage>
#include <QKeySequence>
#include <QLabel>
#include <QLayout>
#include <QMouseEvent>
#include <QObject>
#include <QPoint>
#include <QPointF>
#include <QPushButton>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSize>
#include <QSizePolicy>
#include <QSpacerItem>
#include <QStackedWidget>
#include <QString>
#include <QTimer>
#include <QToolButton>
#include <QVariant>
#include <QWidget>
#include <Qt>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/StorageOptions.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/figure3d/RenderMode.h"
#include "QtRocket/gui/figure/BackgroundSimulation.h"
#include "QtRocket/gui/figure/CaliperManager.h"
#include "QtRocket/gui/figure/CaliperRibbonPanel.h"
#include "QtRocket/gui/figure/DesignPhysics.h"
#include "QtRocket/gui/figure/DesignViewColors.h"
#include "QtRocket/gui/figure/DesignViewImage.h"
#include "QtRocket/gui/figure/DesignViewType.h"
#include "QtRocket/gui/figure/DesignViewZoomModel.h"
#include "QtRocket/gui/figure/RocketFigure.h"
#include "QtRocket/gui/figure/RocketInfo.h"
#include "QtRocket/gui/figure/RulerUnitSelector.h"
#include "QtRocket/gui/figure/ScaleScrollArea.h"
#include "QtRocket/gui/figure/ScaleSelector.h"
#include "QtRocket/gui/figure/View3DImage.h"
#include "QtRocket/gui/figure/View3DOverlay.h"
#include "QtRocket/gui/figure/ViewRotationControl.h"
#include "QtRocket/gui/figure3d/SceneSynchronizer.h"
#include "QtRocket/gui/figure3d/View3D.h"
#include "QtRocket/gui/figure3d/View3DClick.h"
#include "QtRocket/gui/tree/DocumentSelectionModel.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/Icons.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/View3DBackend.h"
#include "QtRocket/gui/util/View3DSurface.h"
#include "QtRocket/gui/widgets/ConfigurationComboBox.h"
#include "QtRocket/gui/widgets/SingleRowScrollArea.h"
#include "QtRocket/gui/widgets/StageSelector.h"
#include "QtRocket/gui/widgets/StyledLabel.h"
#include "QtRocket/gui/widgets/ThemedToggleButton.h"
#include "QtRocket/preferences/DocumentPreferences.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

namespace
{

/// MigLayout's paragraph gap ("gapleft para", "gapright para") between the groups of the ribbon.
constexpr int kParagraphGap = 12;
/// MigLayout's related and unrelated gaps ("gapright rel", "gapright unrel" in the footer).
constexpr int kRelatedGap   = 6;
constexpr int kUnrelatedGap = 12;
/// The info message's size relative to the default font (new StyledLabel(..., -3)).
constexpr double kInfoMessageSize = -3.0;

/// The context of the panel's reports (Guard).
QString context()
{
    return QStringLiteral("Rocket design view");
}

/// Whether @p components holds @p component (Java: List.contains(), by identity).
[[nodiscard]] bool holds(const std::vector<RocketComponent*>& components,
                         const RocketComponent*               component)
{
    return std::ranges::find(components, component) != components.end();
}

/// Whether @p modifiers make a click one of several (event.isShiftDown() ||
/// GUIUtil.isMenuShortcutDown(event)): Shift or Qt's Control, which is the Command key on macOS.
[[nodiscard]] bool isMultipleSelection(Qt::KeyboardModifiers modifiers) noexcept
{
    return modifiers.testFlag(Qt::ShiftModifier) || modifiers.testFlag(Qt::ControlModifier);
}

/// A spacer of @p width pixels for a gap of the ribbon's grid.
void addGap(QGridLayout& layout, int column, int width)
{
    layout.addItem(makeQtOwned<QSpacerItem>(width, 0, QSizePolicy::Fixed, QSizePolicy::Minimum), 1,
                   column);
}

/// The view combo box's item data of @p type (the separator has none).
[[nodiscard]] QVariant viewItemData(DesignViewType type)
{
    return {static_cast<int>(type)};
}

/// Moves @p widget from the layout of @p from into @p layout at @p row, @p column.
void moveInto(QWidget const& from, QWidget& widget, QGridLayout& layout, int row, int column)
{
    from.layout()->removeWidget(&widget);
    layout.addWidget(&widget, row, column);
}

}  // namespace

RocketPanel::RocketPanel(OpenRocketDocument& document, Preferences& preferences, QWidget* parent)
  : QWidget(parent),
    m_document(&document),
    m_preferences(&preferences),
    // The figure in its scroll area with the rulers' unit selector in the corner; addExtras():
    // the carets and the overlay; the rotation control.
    m_figure(makeChild<RocketFigure>(this, document.getRocket(), preferences)),
    m_scrollArea(makeChild<ScaleScrollArea>(this, m_figure)),
    m_rulerUnit(RulerUnitSelector::install(*m_scrollArea)),
    m_physics(makeChild<DesignPhysics>(this, *m_figure, preferences)),
    m_rotation(makeChild<ViewRotationControl>(this, *m_figure, preferences)),
    // The flight part of updateExtras(): after the numbers, at each of their computations.
    m_background(makeChild<BackgroundSimulation>(this, *m_physics, document, preferences)),
    // The calipers (CaliperManager: their positions loaded for the view, as addExtras() loads
    // them), after the numbers, whose CG and CP they snap to.
    m_calipers(makeChild<CaliperManager>(this, *m_figure, *m_physics)),
    // The figure holder, a CardLayout of the scroll pane ("2d") and the 3D view ("3d", added at
    // the first switch to 3D: go3D()).
    m_figureHolder(makeChild<QStackedWidget>(this))
{
    setObjectName(QStringLiteral("rocketPanel"));

    // The figure fitted (scrollPane.setFitting(true)), and fitted again whenever the figure
    // caught up with the rocket and the numbers were computed (the rocket listener's
    // scrollPane.componentResized()).
    m_scrollArea->setObjectName(QStringLiteral("scrollPane"));
    m_scrollArea->setMinimumSize(kFigureMinimumSize);
    m_scrollArea->setFitting(true);
    connect(m_figure, &RocketFigure::rocketChanged, m_scrollArea,
            guarded([this] { m_scrollArea->updateScaling(); }, context()));

    connect(m_rotation, &ViewRotationControl::dragRotationLockChanged, this,
            [this] { updatePanButtons(); });
    updatePanButtons();

    // The 3D view follows the numbers (its carets, updateExtras()'s figure3d.setCaretPositions())
    // and its overlay shows them and the flight block (the HUD's repaint), once it is made.
    connect(m_physics, &DesignPhysics::updated, this,
            guarded([this] { physicsUpdated(); }, context()));
    connect(m_background, &BackgroundSimulation::overlayChanged, this,
            guarded([this] { invalidateOverlay(); }, context()));

    // The ribbon ("insets 0, fill, hidemode 2") and the footer ("fillx, gapy 0, ins 0"), each
    // in a single row scroll pane.
    auto* ribbon = makeChild<QWidget>(this);
    ribbon->setObjectName(QStringLiteral("ribbon"));
    auto* ribbonLayout = makeChild<QGridLayout>(ribbon);
    makeRibbon(*ribbon, *ribbonLayout);
    m_ribbonScroll = makeChild<SingleRowScrollArea>(this, ribbon);
    m_ribbonScroll->setObjectName(QStringLiteral("ribbonScroll"));
    auto* footer = makeChild<QWidget>(this);
    footer->setObjectName(QStringLiteral("bottomRow"));
    makeFooter(*footer);
    auto* footerHolder = makeChild<QWidget>(this);
    m_footerScroll     = makeChild<SingleRowScrollArea>(footerHolder, footer);
    m_footerScroll->setObjectName(QStringLiteral("bottomRowScroll"));
    auto* footerLayout = makeChild<QHBoxLayout>(footerHolder);
    footerLayout->setContentsMargins(kFooterIndent, 0, 0, 0);
    footerLayout->addWidget(m_footerScroll);

    // The figure holder with the scroll pane, at least as large as the figure ("grow, wmin 300lp,
    // hmin 100lp").
    m_figureHolder->setObjectName(QStringLiteral("figureHolder"));
    m_figureHolder->setMinimumSize(kFigureMinimumSize);
    m_figureHolder->addWidget(m_scrollArea);

    // createPanel(): MigLayout "", "[shrink][grow]", "[shrink 0][grow][shrink 0]": the ribbon
    // ("growx, span"), the rotation control ("growx, growy") and the figure holder ("grow"), the
    // footer ("skip, growx, gapleft 25").
    auto* layout = makeChild<QGridLayout>(this);
    layout->addWidget(m_ribbonScroll, 0, 0, 1, 2);
    layout->addWidget(m_rotation, 1, 0);
    layout->addWidget(m_figureHolder, 1, 1);
    layout->addWidget(footerHolder, 2, 1);
    layout->setColumnStretch(1, 1);
    layout->setRowStretch(1, 1);

    // The calipers: the moves without a button (their hover), the hints, Escape in snap mode.
    m_figure->setMouseTracking(true);
    connect(m_calipers, &CaliperManager::infoMessageChanged, this,
            guarded([this] { refreshInfoMessage(); }, context()));
    connect(m_calipers, &CaliperManager::snapModeChanged, this,
            guarded([this](bool active) { snapModeChanged(active); }, context()));
    // The root pane's WHEN_IN_FOCUSED_WINDOW Escape (exitTransientRocketPanelMode), enabled in
    // snap mode and in pan mode only, so that it takes Escape from no widget of the window
    // otherwise.
    m_snapEscape = makeChild<QShortcut>(this, QKeySequence(Qt::Key_Escape));
    m_snapEscape->setObjectName(QStringLiteral("exitTransientRocketPanelMode"));
    m_snapEscape->setContext(Qt::WindowShortcut);
    m_snapEscape->setEnabled(false);
    connect(m_snapEscape, &QShortcut::activated, this,
            guarded(
                [this] {
                    if (m_calipers->isSnapModeActive())
                    {
                        m_calipers->exitSnapMode();
                    }
                    if (isPanViewModeActive())
                    {
                        setPanViewModeActive(false);
                    }
                },
                context()));

    // The design view's colours: the document's, else the application's defaults, else the
    // theme's (updateBackgroundColors(), updateTextColors()), followed as they change.
    m_documentPreferencesConnection = document.getDocumentPreferences().changed().connect(guarded(
        [this] {
            updateBackgroundColors();
            updateTextColors();
        },
        context()));
    updateBackgroundColors();
    updateTextColors();

    m_figure->installEventFilter(this);
    m_viewSelector->installEventFilter(this);
    m_scaleSelector->scaleCombo()->installEventFilter(this);
}

RocketPanel::~RocketPanel()
{
    m_figure->removeEventFilter(this);
    m_viewSelector->removeEventFilter(this);
    m_scaleSelector->scaleCombo()->removeEventFilter(this);
}

void RocketPanel::makeRibbon(QWidget& ribbon, QGridLayout& layout)
{
    layout.setContentsMargins(0, 0, 0, 0);
    Rocket& rocket = m_document->getRocket();

    // cell 0: the view type.
    //: RocketPanel.lbl.ViewType
    layout.addWidget(makeChild<QLabel>(&ribbon, tr("View Type:")), 0, 0);
    m_viewSelector = makeChild<QComboBox>(&ribbon);
    m_viewSelector->setObjectName(QStringLiteral("viewSelector"));
    // VIEW_TYPE.getAvailableViewTypes(false): the 2D views; setView3DServices() adds the 3D ones.
    for (const FigureView view : kViewTypes)
    {
        const DesignViewType type = designViewTypeOf(view);
        m_viewSelector->addItem(viewTypeText(type), viewItemData(type));
    }
    // VIEW_TYPE.getDefaultViewType(): the side view.
    m_viewSelector->setCurrentIndex(viewIndexOf(kDefaultDesignViewType));
    connect(m_viewSelector, &QComboBox::currentIndexChanged, this,
            guarded([this](int index) { viewTypeChosen(index); }, context()));
    layout.addWidget(m_viewSelector, 1, 0);

    // cells 1-3: the zoom (the 2D figure's scale relative to the fit, or the 3D view's zoom), its
    // controls taken from the selector into the ribbon as Java's RocketPanel takes them: zoom out
    // ("gapleft para"), "Zoom:" over the combo box ("spanx 2"), zoom in, zoom to fit and the pan
    // mode's toggle ("split 3").
    m_zoomModel     = makeChild<DesignViewZoomModel>(this, m_scrollArea);
    m_scaleSelector = makeChild<ScaleSelector>(&ribbon, m_zoomModel);
    m_scaleSelector->setObjectName(QStringLiteral("scaleSelector"));
    m_scaleSelector->hide();
    addGap(layout, 1, kParagraphGap);
    moveInto(*m_scaleSelector, *m_scaleSelector->zoomOutButton(), layout, 1, 2);
    //: RocketPanel.lbl.Zoom
    layout.addWidget(makeChild<QLabel>(&ribbon, tr("Zoom:")), 0, 3, 1, 2);
    moveInto(*m_scaleSelector, *m_scaleSelector->scaleCombo(), layout, 1, 3);
    moveInto(*m_scaleSelector, *m_scaleSelector->zoomInButton(), layout, 1, 4);
    moveInto(*m_scaleSelector, *m_scaleSelector->zoomFitButton(), layout, 1, 5);
    // The pan mode's toggle (new JToggleButton(Icons.PAN_VIEW), "cell 3 1"): the move icon in
    // both states (the selected state shows as the button's own); its action is the user's click.
    m_panView = makeChild<QToolButton>(&ribbon);
    m_panView->setObjectName(QStringLiteral("panViewButton"));
    m_panView->setIcon(Icons::icon(Icons::Id::PAN_VIEW));
    m_panView->setCheckable(true);
    connect(m_panView, &QToolButton::clicked, this,
            guarded([this] { updatePanViewUiState(); }, context()));
    layout.addWidget(m_panView, 1, 6);
    updatePanViewButtonAvailability();

    // cell 4: Show CG/CP ("cell 4 0, gapleft para") over the calipers' toggle ("cell 4 1, gapleft
    // para").
    addGap(layout, 7, kParagraphGap);
    //: RocketPanel.checkbox.ShowCGCP
    m_showCgCp = makeChild<QCheckBox>(&ribbon, tr("Show CG/CP"));
    m_showCgCp->setObjectName(QStringLiteral("showCGCP"));
    m_showCgCp->setChecked(true);
    //: RocketPanel.checkbox.ShowCGCP.ttip
    m_showCgCp->setToolTip(
        tr("Disabling this checkbox hides the CG and CP markings in the rocket view."));
    connect(m_showCgCp, &QCheckBox::toggled, this,
            guarded(
                [this](bool checked) {
                    m_figure->setDrawCarets(checked);
                    // figure3d.setDrawCarets(): the 3D view's carets, never its overlay's texts.
                    if (m_view3D != nullptr)
                    {
                        m_view3D->setDrawCarets(checked);
                    }
                    updateFigures();
                },
                context()));
    layout.addWidget(m_showCgCp, 0, 8);

    // Calipers toggle button - directly enables/disables the caliper tool (off at first).
    //: RocketPanel.checkbox.Calipers
    m_showCalipers =
        makeChild<ThemedToggleButton>(&ribbon, tr("Calipers"), Icons::icon(Icons::Id::RULER));
    m_showCalipers->setObjectName(QStringLiteral("showCalipersButton"));
    //: RocketPanel.checkbox.Calipers.ttip
    m_showCalipers->setToolTip(
        tr("Show/hide the calipers in the rocket view. The calipers tool can be used to measure "
           "distances between points and edges in the rocket design."));
    m_showCalipers->setChecked(false);
    layout.addWidget(m_showCalipers, 1, 8, Qt::AlignLeft);

    // cell 5: the inline caliper controls ("spany 2, gapleft para, gapright para, aligny
    // center"), shown only when the calipers are on; hidemode 2: hidden, neither the panel nor
    // its gaps take room, so the gaps are the panel's own margins.
    m_caliperRibbon = makeChild<CaliperRibbonPanel>(&ribbon, *m_calipers);
    m_caliperRibbon->setContentsMargins(kParagraphGap, 0, kParagraphGap, 0);
    m_caliperRibbon->setVisible(false);
    layout.addWidget(m_caliperRibbon, 0, 9, 2, 1, Qt::AlignVCenter);
    connect(m_showCalipers, &QAbstractButton::toggled, this,
            guarded(
                [this](bool enabled) {
                    m_calipers->setEnabled(enabled);
                    updateCaliperUiState();
                    updateFigures();
                },
                context()));
    updateCaliperUiState();

    // cell 6: the vertical separator ("spany 2, gapright para"), 0.7 of the ribbon's height so
    // far.
    auto* separator = makeChild<QFrame>(&ribbon);
    separator->setObjectName(QStringLiteral("ribbonSeparator"));
    separator->setFrameShape(QFrame::VLine);
    separator->setFrameShadow(QFrame::Sunken);
    separator->setFixedHeight(static_cast<int>(kSeparatorHeight * layout.sizeHint().height()));
    layout.addWidget(separator, 0, 10, 2, 1, Qt::AlignVCenter);
    addGap(layout, 11, kParagraphGap);

    // cell 7: the stages ("pushx": the column takes the room left).
    //: RocketPanel.lbl.Stages
    layout.addWidget(makeChild<QLabel>(&ribbon, tr("Stages:")), 0, 12);
    m_stages = makeChild<StageSelector>(&ribbon, rocket);
    m_stages->setObjectName(QStringLiteral("stageSelector"));
    layout.addWidget(m_stages, 1, 12);
    layout.setColumnStretch(12, 1);

    // cell 8: the flight configuration ("width 16%, wmin 100").
    //: RocketPanel.lbl.Flightcfg
    layout.addWidget(makeChild<QLabel>(&ribbon, tr("Flight configuration:")), 0, 13);
    m_configurations = makeChild<ConfigurationComboBox>(&ribbon, rocket, *m_preferences);
    m_configurations->setObjectName(QStringLiteral("configComboBox"));
    m_configurations->setMinimumWidth(kConfigurationMinimumWidth);
    layout.addWidget(m_configurations, 1, 13);
}

void RocketPanel::makeFooter(QWidget& footer)
{
    auto* layout = makeChild<QHBoxLayout>(&footer);
    layout->setContentsMargins(0, 0, 0, 0);

    // The hint ("wmin 0, growx, pushx"): the calipers' info message (RocketPanel.lbl.infoMessage
    // while they are off).
    m_infoMessage = makeChild<StyledLabel>(
        &footer, CaliperManager::infoMessageText(m_calipers->infoMessage()), kInfoMessageSize);
    m_infoMessage->setObjectName(QStringLiteral("infoMessage"));
    layout->addWidget(m_infoMessage, 1);
    refreshInfoMessage();

    //// Configure display button ("right, gapright rel")
    //: RocketPanel.btn.configureDisplay
    m_configureDisplay = makeChild<QPushButton>(&footer, tr("View settings"));
    m_configureDisplay->setIcon(Icons::icon(Icons::Id::CONFIGURE_DISPLAY));
    m_configureDisplay->setObjectName(QStringLiteral("configureDisplayButton"));
    //: RocketPanel.btn.configureDisplay.ttip
    m_configureDisplay->setToolTip(tr("Design view display settings"));
    connect(m_configureDisplay, &QPushButton::clicked, this,
            [this] { Q_EMIT displaySettingsRequested(); });
    layout->addWidget(m_configureDisplay);
    layout->addSpacing(kRelatedGap);

    //// Screenshot button ("right, gapright unrel")
    //: RocketPanel.btn.captureDesignView
    m_screenshot = makeChild<QPushButton>(&footer, tr("Capture"));
    m_screenshot->setIcon(Icons::icon(Icons::Id::SCREENSHOT));
    m_screenshot->setObjectName(QStringLiteral("screenshotButton"));
    //: RocketPanel.btn.captureDesignView.ttip
    m_screenshot->setToolTip(tr("Capture design view"));
    connect(m_screenshot, &QPushButton::clicked, this, [this] { Q_EMIT captureRequested(); });
    layout->addWidget(m_screenshot);
    layout->addSpacing(kUnrelatedGap);

    // Show warnings: the document's preference.
    //: RocketPanel.check.showWarnings
    m_showWarnings = makeChild<QCheckBox>(&footer, tr("Show warnings"));
    m_showWarnings->setObjectName(QStringLiteral("showWarnings"));
    m_showWarnings->setChecked(m_document->getDocumentPreferences().getBoolean(
        DocumentPreferences::kPrefShowWarnings, true));
    //: RocketPanel.check.showWarnings.ttip
    m_showWarnings->setToolTip(tr("Show/hide geometry warnings in the rocket design view."));
    m_physics->setShowWarnings(m_showWarnings->isChecked());
    connect(m_showWarnings, &QCheckBox::toggled, this,
            guarded(
                [this](bool checked) {
                    m_document->getDocumentPreferences().putBoolean(
                        DocumentPreferences::kPrefShowWarnings, checked);
                    m_physics->setShowWarnings(checked);
                    // figure3d.setShowWarnings(): the overlay's RocketInfo is the one just set
                    // (OpenRocket bug 118's fix); HUDPanel.setShowWarnings() repaints it.
                    invalidateOverlay();
                },
                context()));
    layout->addWidget(m_showWarnings);
}

QString RocketPanel::viewTypeText(FigureView view)
{
    switch (view)
    {
        case FigureView::TOP:
            //: RocketPanel.FigTypeAct.TopView
            return tr("Top view");
        case FigureView::SIDE:
            //: RocketPanel.FigTypeAct.SideView
            return tr("Side view");
        case FigureView::BACK:
            //: RocketPanel.FigTypeAct.BackView
            return tr("Back view");
    }
    bug("A view that the design view does not show");
}

QString RocketPanel::viewTypeText(DesignViewType type)
{
    if (const std::optional<FigureView> view = figureViewOf(type); view.has_value())
    {
        return viewTypeText(*view);
    }
    switch (type)
    {
        case DesignViewType::FIGURE_3D:
            //: RocketPanel.FigTypeAct.Figure3D
            return tr("3D Figure");
        case DesignViewType::UNFINISHED:
            //: RocketPanel.FigTypeAct.Unfinished
            return tr("3D Unfinished");
        case DesignViewType::FINISHED:
            //: RocketPanel.FigTypeAct.Finished
            return tr("3D Finished");
        case DesignViewType::TOP_VIEW:
        case DesignViewType::SIDE_VIEW:
        case DesignViewType::BACK_VIEW:
            break;
    }
    bug("A view that the design view does not show");
}

double RocketPanel::dragRotation(double originalRotation, int dy, int height, bool snap) noexcept
{
    // handleMouseDragged(), operation for operation.
    const double rotationOffset = (static_cast<double>(dy) / height) * std::numbers::pi;
    double       rotation       = originalRotation - rotationOffset;
    // Ensure the rotation is within the range [0, 2*PI] (Java's %: the sign of the dividend).
    rotation = std::fmod(rotation + (2 * std::numbers::pi), 2 * std::numbers::pi);
    if (snap)
    {
        rotation = ViewRotationControl::snapRotation(rotation);
    }
    return rotation;
}

FigureView RocketPanel::viewType() const noexcept
{
    return m_figure->view();
}

void RocketPanel::setViewType(FigureView view)
{
    setDesignViewType(designViewTypeOf(view));
}

void RocketPanel::setDesignViewType(DesignViewType type)
{
    // setViewType(): a 3D view without 3D is the default view; then through the combo box.
    if (!m_views3DOffered && is3DViewType(type))
    {
        type = kDefaultDesignViewType;
    }
    const int index = viewIndexOf(type);
    QTROCKET_ASSERT(index >= 0);
    m_viewSelector->setCurrentIndex(index);
}

int RocketPanel::viewIndexOf(DesignViewType type) const
{
    return m_viewSelector->findData(viewItemData(type));
}

void RocketPanel::viewTypeChosen(int index)
{
    if (index < 0)
    {
        return;
    }
    const QVariant item = m_viewSelector->itemData(index);
    if (!item.isValid())
    {
        // The separator is no choice (the model's setSelectedItem() ignores it): the view shown
        // stays selected.
        const QSignalBlocker blocker(m_viewSelector);
        m_viewSelector->setCurrentIndex(viewIndexOf(m_currentViewType));
        return;
    }
    applyViewTypeSelection(static_cast<DesignViewType>(item.toInt()));
}

void RocketPanel::applyViewTypeSelection(DesignViewType type)
{
    if (!m_views3DOffered && is3DViewType(type))
    {
        type = kDefaultDesignViewType;
    }
    // The calipers keep the positions of each 2D view themselves (CaliperManager follows the
    // figure's view: Java's saveCurrentCaliperState() and loadCaliperStateForView()).
    m_currentViewType = type;
    if (const std::optional<RenderMode> mode = renderModeOf(type); mode.has_value())
    {
        // figure3d.setType(), go3D(), updateRulers().
        makeView3D().setRenderMode(*mode);
        go3D();
        updateRulers();
        return;
    }
    if (const std::optional<FigureView> view = figureViewOf(type); view.has_value())
    {
        m_figure->setView(*view);
    }
    // When switching from side view to back view, the CP and CG markers are cleared: the
    // numbers again; then go2D(), and the rulers' unit to the default.
    updateExtras();
    go2D();
    updateRulers();
}

void RocketPanel::go3D()
{
    if (!m_views3DOffered)
    {
        go2D();
        return;
    }
    if (m_is3D)
    {
        return;
    }
    m_calipers->onSwitchTo3D();
    m_is3D = true;
    updateCaliperUiState();
    updatePanViewButtonAvailability();
    // figureCardLayout.show(figureHolder, "3d"): the 3D view in the holder's place, at its size
    // (the surface takes the view's size when it is made).
    View3D& view = makeView3D();
    if (m_figureHolder->indexOf(&view) < 0)
    {
        m_figureHolder->addWidget(&view);
    }
    m_figureHolder->setCurrentWidget(&view);
    view.setGeometry(m_figureHolder->contentsRect());
    // figure3d.startRendering(): a scene that cannot be made shows the failure panel for the
    // window and throws, reported here (Guard), as every call into the core.
    Guard::run([&view] { view.startRendering(); }, context());
    // The highlight on the scene as it is now: made again for the changes of the design in 2D,
    // which kept only the selection the view had.
    reapplyHighlight();
    m_rotation->setEnabled(false);
    // scaleSelector.update(): the 3D view's zoom.
    m_zoomModel->setShows3D(true);
    updateTextColors();
    updatePanViewUiState();
    focus3DView();
}

void RocketPanel::go2D()
{
    if (!m_is3D)
    {
        return;
    }
    m_is3D = false;
    setPanViewModeActive(false);
    updatePanViewButtonAvailability();
    m_figureHolder->setCurrentWidget(m_scrollArea);
    if (m_view3D != nullptr)
    {
        m_view3D->stopRendering();
    }
    m_calipers->onSwitchTo2D();
    m_rotation->setEnabled(true);
    updatePanViewUiState();
    // scaleSelector.update(): the 2D figure's zoom.
    m_zoomModel->setShows3D(false);
    updateCaliperUiState();
    // Update background and text colors for 2D view.
    updateBackgroundColors();
    updateTextColors();
}

bool RocketPanel::isPanViewModeActive() const noexcept
{
    return m_panView != nullptr && m_panView->isChecked();
}

void RocketPanel::setPanViewModeActive(bool active)
{
    if (m_panView != nullptr && m_panView->isChecked() != active)
    {
        m_panView->setChecked(active);
    }
    updatePanViewUiState();
}

void RocketPanel::updatePanViewUiState()
{
    const bool active = isPanViewModeActive();
    updatePanViewButtonTooltip(active);
    if (m_view3D != nullptr)
    {
        // figure3d.setPanModeEnabled(): the view's drag and cursor, and the HUD's hint.
        m_view3D->setPanModeEnabled(active);
    }
    if (m_overlay != nullptr)
    {
        m_overlay->setPanModeEnabled(active);
    }
    updateCursor();
    refreshInfoMessage();
    updateEscapeShortcut();
    if (active)
    {
        if (m_is3D)
        {
            focus3DView();
        }
        else
        {
            m_scrollArea->setFocus(Qt::OtherFocusReason);
        }
    }
}

void RocketPanel::updatePanViewButtonAvailability()
{
    // Always shown (setVisible(true)), enabled in 3D only.
    m_panView->setEnabled(m_is3D);
    updatePanViewButtonTooltip(isPanViewModeActive());
}

void RocketPanel::updatePanViewButtonTooltip(bool active)
{
    QString tooltip;
    if (!m_is3D)
    {
        //: RocketPanel.btn.panView.disabled2D.ttip
        tooltip =
            tr("<html>Pan mode is disabled in 2D view.<br>Middle- or right-drag to pan, or "
               "lock view rotation and click-drag.</html>");
    }
    else if (active)
    {
        //: RocketPanel.btn.panView.active.ttip
        tooltip = tr("Pan mode is active. Click again or press Escape to exit.");
    }
    else
    {
        //: RocketPanel.btn.panView.ttip
        tooltip = tr("Pan mode is inactive. Click to keep it active.");
    }
    m_panView->setToolTip(tooltip);
    m_panView->setAccessibleDescription(tooltip);
}

void RocketPanel::refreshInfoMessage()
{
    if (m_infoMessage == nullptr)
    {
        return;
    }
    if (isPanViewModeActive())
    {
        //: RocketPanel.lbl.infoMessage.panMode
        m_infoMessage->setText(
            tr("<html>Pan mode active &nbsp;&nbsp; Click+drag to pan "
               "&nbsp;&nbsp; Click the hand button again or press Escape to "
               "exit"));
        return;
    }
    m_infoMessage->setText(CaliperManager::infoMessageText(m_calipers->infoMessage()));
}

void RocketPanel::updateEscapeShortcut()
{
    if (m_snapEscape != nullptr)
    {
        m_snapEscape->setEnabled(m_calipers->isSnapModeActive() || isPanViewModeActive());
    }
}

void RocketPanel::focus3DView()
{
    if (m_view3D == nullptr)
    {
        return;
    }
    if (View3DSurface* const surface = m_view3D->surface(); surface != nullptr)
    {
        surface->widget().setFocus(Qt::OtherFocusReason);
    }
}

void RocketPanel::updatePanButtons()
{
    // shouldPanOnDrag(): the middle and the right button always, the left one while the rotation
    // lock is on.
    Qt::MouseButtons buttons = Qt::MiddleButton | Qt::RightButton;
    if (m_rotation->isDragRotationLocked())
    {
        buttons |= Qt::LeftButton;
    }
    m_scrollArea->setPanButtons(buttons);
}

void RocketPanel::updateCaliperUiState()
{
    // The toggle disabled and unchecked in 3D, the controls hidden; the toggle's own action is the
    // user's (Java's setSelected() fires no ActionListener).
    const bool shown = !m_is3D && m_calipers->isEnabled();
    m_showCalipers->setEnabled(!m_is3D);
    {
        const QSignalBlocker blocker(m_showCalipers);
        m_showCalipers->setChecked(shown);
    }
    m_caliperRibbon->setVisible(shown);
}

void RocketPanel::snapModeChanged(bool active)
{
    updateEscapeShortcut();
    if (active && !m_is3D)
    {
        // Request focus on scrollPane when entering snap mode
        m_scrollArea->setFocus(Qt::OtherFocusReason);
    }
}

void RocketPanel::updateCursor()
{
    // getViewportCursor(): the move cursor in pan mode, the hand over a caliper in 2D.
    if (isPanViewModeActive())
    {
        m_figure->setCursor(Qt::SizeAllCursor);
    }
    else if (!m_is3D && m_calipers->isAnyLineHovered())
    {
        m_figure->setCursor(Qt::PointingHandCursor);
    }
    else
    {
        m_figure->unsetCursor();
    }
}

void RocketPanel::updateBackgroundColors()
{
    // Update 2D view background: document preference -> application default -> theme default
    // (an invalid colour).
    m_figure->setCustomBackgroundColor(
        DesignViewColors::customColor(m_document->getDocumentPreferences(), *m_preferences,
                                      DesignViewColors::Item::BACKGROUND_2D)
            .value_or(QColor()));
    // Update 3D view background: document preference -> application default -> theme default
    // (none, which the 3D view follows itself at a change of the palette: OpenRocket bug 121).
    if (m_view3D != nullptr)
    {
        m_view3D->setCustomBackgroundColor(
            DesignViewColors::customColor(m_document->getDocumentPreferences(), *m_preferences,
                                          DesignViewColors::Item::BACKGROUND_3D)
                .value_or(QColor()));
    }
}

void RocketPanel::updateTextColors()
{
    // Get the 2D and the 3D text colour: document preference -> application default -> theme
    // default (an invalid colour).
    const DocumentPreferences& documentPreferences = m_document->getDocumentPreferences();
    const QColor textColor2D = DesignViewColors::customColor(documentPreferences, *m_preferences,
                                                             DesignViewColors::Item::TEXT_2D)
                                   .value_or(QColor());
    const QColor textColor3D = DesignViewColors::customColor(documentPreferences, *m_preferences,
                                                             DesignViewColors::Item::TEXT_3D)
                                   .value_or(QColor());
    // Set the custom text colors (when set, applies to all text types).
    RocketInfo& info = m_physics->info();
    info.setCustomTextColors(textColor2D, textColor3D);
    if (m_view3D != nullptr)
    {
        m_view3D->setCustomTextColor(textColor3D);
    }
    // Set the current view type.
    info.set3DView(m_is3D);
    m_figure->update();
    invalidateOverlay();
}

void RocketPanel::changeEvent(QEvent* event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::PaletteChange && m_physics != nullptr)
    {
        Guard::run(
            [this] {
                updateBackgroundColors();
                updateTextColors();
            },
            context());
    }
}

void RocketPanel::setView3DServices(const GuiServices& services)
{
    QTROCKET_ASSERT(!m_view3DServices.has_value());
    m_view3DServices = services;
    // RocketPanel's enable3d = RocketFigure3d.is3dEnabled(), read once, in its constructor
    // (RocketPanel.java:335-336; O-M6-22).
    m_views3DOffered = View3DBackend::viewsOfferedBy(services.view3DBackend());
    if (m_views3DOffered)
    {
        // VIEW_TYPE.getAvailableViewTypes(true): the separator, then the 3D views.
        m_viewSelector->insertSeparator(m_viewSelector->count());
        for (const DesignViewType type : kViewTypes3D)
        {
            m_viewSelector->addItem(viewTypeText(type), viewItemData(type));
        }
    }
}

View3D& RocketPanel::makeView3D()
{
    // Offered only by the services' backend (setView3DServices()).
    if (!m_views3DOffered || !m_view3DServices.has_value())
    {
        bug("RocketPanel::makeView3D(): the panel offers no 3D view");
    }
    if (m_view3D == nullptr)
    {
        // RocketPanel's figure3d (new RocketFigure3d(document)), hidden until the first go3D()
        // takes it into the figure holder; its background as updateBackgroundColors() gives it,
        // its zoom the zoom model's in 3D (the ScaleSelector's listener on figure3d).
        m_view3D = makeChild<View3D>(this, *m_document, *m_view3DServices);
        m_view3D->setObjectName(QStringLiteral("figure3d"));
        m_view3D->hide();
        m_zoomModel->setView3D(m_view3D);
        // The HUD over it (O-M6-9): the numbers' RocketInfo, the 2D figure's (OpenRocket bug
        // 118: Java's RocketFigure3d paints a RocketInfo of its own).
        m_overlay = makeChild<View3DOverlay>(m_view3D, m_physics->info());
        m_overlay->setPanModeEnabled(isPanViewModeActive());
        // What RocketPanel's constructor gives Java's figure3d (and valueChanged() and
        // updateExtras() later): the highlight, the carets and whether they show, the colours.
        m_view3D->setHighlightedComponents(m_highlightedIds);
        m_view3D->setDrawCarets(m_showCgCp->isChecked());
        updateCarets3D();
        updateBackgroundColors();
        updateTextColors();
        // figure3d.addComponentSelectionListener(): the clicks through the click rules.
        connect(m_view3D, &View3D::sceneClicked, this,
                guarded([this](const View3DClick& click) { sceneClicked(click); }, context()));
    }
    return *m_view3D;
}

void RocketPanel::setSelectionModel(DocumentSelectionModel* selection)
{
    m_selection = selection;
}

void RocketPanel::setHighlightedComponents(std::span<RocketComponent* const> components)
{
    const std::vector<const RocketComponent*> highlighted(components.begin(), components.end());
    m_figure->setSelection(highlighted);
    // figure3d.setSelection(components): the 3D view outlines them, by id.
    m_highlightedIds.clear();
    m_highlightedIds.reserve(highlighted.size());
    for (const RocketComponent* component : highlighted)
    {
        m_highlightedIds.push_back(component->getId());
    }
    if (m_view3D == nullptr)
    {
        return;
    }
    m_view3D->setHighlightedComponents(m_highlightedIds);
    // After a change of the tree the 3D view makes its scene again at the next turn of the event
    // loop (SceneSynchronizer), keeping only the selection it had, of the components it drew: the
    // highlight goes to it again then (queued after the rebuild), so that a component that joined
    // the tree and the highlight at once is outlined too. Java's figure3d.setSelection() selects in
    // the old scene and its rebuild keeps that selection: such a component stays without its
    // outline until the selection changes again.
    const SceneSynchronizer* const synchronizer = m_view3D->sceneSynchronizer();
    if (synchronizer != nullptr && synchronizer->isRebuildPending() && !m_highlightQueued)
    {
        m_highlightQueued = true;
        QTimer::singleShot(0, this, guarded([this] { reapplyHighlight(); }, context()));
    }
}

void RocketPanel::reapplyHighlight()
{
    m_highlightQueued = false;
    if (m_view3D != nullptr)
    {
        m_view3D->setHighlightedComponents(m_highlightedIds);
    }
}

void RocketPanel::updateExtras()
{
    m_physics->update();
}

void RocketPanel::setSimulationExecutor(SimulationExecutor* executor)
{
    m_background->setExecutor(executor, window());
}

void RocketPanel::updateFigures()
{
    // The 2D figure also in 3D (it follows the rocket while hidden: the class comment), and the
    // 3D view while it shows.
    m_figure->updateFigure();
    if (m_is3D && m_view3D != nullptr)
    {
        // figure3d.updateFigure(): the scene, and the HUD repainted (markHudForUpdate()).
        m_view3D->updateFigure();
        invalidateOverlay();
    }
}

void RocketPanel::physicsUpdated()
{
    updateCarets3D();
    // The HUD's rocket listener: its numbers again (refreshRocketInfo()), repainted.
    invalidateOverlay();
}

void RocketPanel::updateCarets3D()
{
    if (m_view3D == nullptr)
    {
        return;
    }
    // updateExtras(): figure3d.setCaretPositions(cg, cp) for a design with a length, else at
    // invalid positions; the renderer's carets decide with the length
    // (CaretsPassState::setPositionsOfDesign()).
    const DesignPhysics::Physics& physics = m_physics->physics();
    m_view3D->setCaretPositions(physics.cg, physics.cp, physics.length);
}

void RocketPanel::invalidateOverlay()
{
    if (m_overlay != nullptr)
    {
        m_overlay->invalidate();
    }
}

void RocketPanel::updateRulers()
{
    m_scrollArea->updateRulerUnit();
}

QImage RocketPanel::capturePreviewImage(FigureView view, int targetWidth, int minHeight,
                                        int maxHeight)
{
    // capturePreviewImage() of a 2D view: create2DPreviewFigure() at resolveRenderHeight(), then
    // scaleForPreview(). The holder counts while it is visible (class comment).
    const int    holderHeight = m_figureHolder->isVisible() ? m_figureHolder->height() : 0;
    const int    height       = DesignViewImage::renderHeight(holderHeight, minHeight, maxHeight);
    const QImage source       = DesignViewImage::render2D(*this, view, QSize(targetWidth, height));
    return DesignViewImage::scaleForPreview(source, targetWidth, minHeight, maxHeight);
}

QImage RocketPanel::capturePreviewImage(DesignViewType type, int targetWidth, int minHeight,
                                        int maxHeight)
{
    if (const std::optional<FigureView> view = figureViewOf(type); view.has_value())
    {
        return capturePreviewImage(*view, targetWidth, minHeight, maxHeight);
    }
    // create3DPreviewFigure(): only while that 3D view shows, its frame of the moment with the
    // overlay (figure3d.captureImage()); none otherwise (scaleForPreview(null) is null).
    if (!m_views3DOffered || m_currentViewType != type || m_view3D == nullptr)
    {
        return {};
    }
    const Result<QImage> source = View3DImage::capture(*m_view3D, m_overlay);
    if (!source.has_value())
    {
        return {};
    }
    return DesignViewImage::scaleForPreview(*source, targetWidth, minHeight, maxHeight);
}

std::optional<std::vector<std::byte>> RocketPanel::createPreviewPng(DesignViewType type,
                                                                    int targetWidth, int minHeight,
                                                                    int maxHeight)
{
    if (const std::optional<FigureView> view = figureViewOf(type); view.has_value())
    {
        return createPreviewPng(*view, targetWidth, minHeight, maxHeight);
    }
    // createPreviewPng(): null for a null image.
    const QImage image = capturePreviewImage(type, targetWidth, minHeight, maxHeight);
    if (image.isNull())
    {
        return std::nullopt;
    }
    Result<std::vector<std::byte>> png = DesignViewImage::pngBytes(image);
    if (!png.has_value())
    {
        return std::nullopt;
    }
    return std::move(*png);
}

std::optional<std::vector<std::byte>> RocketPanel::createPreviewPng(FigureView view,
                                                                    int targetWidth, int minHeight,
                                                                    int maxHeight)
{
    Result<std::vector<std::byte>> png =
        DesignViewImage::pngBytes(capturePreviewImage(view, targetWidth, minHeight, maxHeight));
    if (!png.has_value())
    {
        return std::nullopt;
    }
    return std::move(*png);
}

bool RocketPanel::attachPreviewToDocument(OpenRocketDocument& document, FigureView view,
                                          int targetWidth, int minHeight, int maxHeight)
{
    std::optional<std::vector<std::byte>> png =
        createPreviewPng(view, targetWidth, minHeight, maxHeight);
    if (!png.has_value() || png->empty())
    {
        document.getDefaultStorageOptions().clearPreviewImage();
        return false;
    }
    document.getDefaultStorageOptions().setPreviewImage(std::move(png));
    return true;
}

bool RocketPanel::attachPreviewToDocument(OpenRocketDocument& document, DesignViewType type,
                                          int targetWidth, int minHeight, int maxHeight)
{
    std::optional<std::vector<std::byte>> png =
        createPreviewPng(type, targetWidth, minHeight, maxHeight);
    if (!png.has_value() || png->empty())
    {
        document.getDefaultStorageOptions().clearPreviewImage();
        return false;
    }
    document.getDefaultStorageOptions().setPreviewImage(std::move(png));
    return true;
}

std::optional<std::vector<std::byte>> RocketPanel::createFilePreviewPng()
{
    // BasicFrame.generatePreviewImage() after its check for a RocketPanel.
    const DesignViewType type = DesignViewImage::filePreviewViewType(*m_preferences);
    std::optional<std::vector<std::byte>> png =
        createPreviewPng(type, DesignViewImage::kPreviewWidth, DesignViewImage::kPreviewMinHeight,
                         DesignViewImage::kPreviewMaxHeight);
    if (png.has_value() && png->empty())
    {
        png.reset();
    }
    return png;
}

QImage RocketPanel::captureViewImage()
{
    // captureViewScreenshot(): the view shown (currentViewType) at the figure holder's size, its
    // height as both bounds.
    const int width  = m_figureHolder->width();
    const int height = m_figureHolder->height();
    return capturePreviewImage(m_currentViewType, width, height, height);
}

QSize RocketPanel::sizeHint() const
{
    return kPreferredSize;
}

QSize RocketPanel::minimumSizeHint() const
{
    QSize hint = QWidget::minimumSizeHint();
    hint.rheight() -=
        m_ribbonScroll->horizontalScrollBarSpace() + m_footerScroll->horizontalScrollBarSpace();
    return hint;
}

bool RocketPanel::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_figure)
    {
        bool taken = false;
        Guard::run([this, event, &taken] { taken = figureMouseEvent(*event); }, context());
        return taken;
    }
    if (event->type() == QEvent::Wheel &&
        (watched == m_viewSelector || watched == m_scaleSelector->scaleCombo()))
    {
        // A Swing combo box takes no wheel: on to the ribbon's scroll pane.
        event->ignore();
        return true;
    }
    return QWidget::eventFilter(watched, event);
}

bool RocketPanel::figureMouseEvent(QEvent& event)
{
    if (event.type() == QEvent::Leave)
    {
        // mouseExited(): the calipers' hover is cleared, the cursor follows.
        m_calipers->handleMouseExited();
        updateCursor();
        return false;
    }
    if (event.type() == QEvent::ContextMenu)
    {
        // The right button's click asks for the popup (Java's mouseClicked()); the platform's
        // context menu event goes no further, where a window would show a menu of its own.
        event.accept();
        return true;
    }
    auto* const mouse = dynamic_cast<QMouseEvent*>(&event);
    if (mouse == nullptr)
    {
        return false;
    }
    switch (event.type())
    {
        case QEvent::MouseButtonPress:
        case QEvent::MouseButtonDblClick:
            return figurePressed(*mouse);
        case QEvent::MouseMove:
            return figureMoved(*mouse);
        case QEvent::MouseButtonRelease:
            return figureReleased(*mouse);
        default:
            return false;
    }
}

bool RocketPanel::figurePressed(QMouseEvent& event)
{
    const bool anotherButtonDown = m_press.button != Qt::NoButton &&
                                   m_press.button != event.button() &&
                                   event.buttons().testFlag(m_press.button);
    // In snap mode, disable normal mouse press behavior (component selection, etc.): every press
    // is taken (no pan), a second button's too, and the first button's click comes at its release.
    if (m_calipers->isSnapModeActive())
    {
        if (!anotherButtonDown)
        {
            m_press          = Press{.button           = event.button(),
                                     .viewportPosition = viewportPosition(event),
                                     .doubleClick      = event.type() == QEvent::MouseButtonDblClick};
            m_press.calipers = true;
        }
        event.accept();
        return true;
    }
    if (anotherButtonDown)
    {
        return false;  // another button is down: this one is neither a click nor a drag
    }
    // A press whose release never came (the mouse released elsewhere) is forgotten.
    m_press = Press{.button           = event.button(),
                    .viewportPosition = viewportPosition(event),
                    .doubleClick      = event.type() == QEvent::MouseButtonDblClick};
    // shouldRotateOnDrag(): the left button, the rotation lock off; any other press is the scroll
    // area's to pan (its pan buttons), as the figure leaves it unaccepted.
    if (event.button() == Qt::LeftButton && !m_rotation->isDragRotationLocked())
    {
        m_press.rotating         = true;
        m_press.originalRotation = m_figure->rotation();
    }
    // Check if clicking on a caliper handle or out-of-view indicator: the drag of a line, or a
    // press there that does not pan (so that its click can bring the line back).
    if (event.button() == Qt::LeftButton && m_calipers->handleMousePressed(event.position()))
    {
        // The line's drag takes every move of the press: Java's mouseDragged() hands them to the
        // calipers until a release, and every release ends both the drag and dragRotating, so a
        // press that drags a line never rotates (also after another button's release has ended
        // the drag while this one is still down).
        m_press.calipers = true;
        m_press.rotating = false;
        event.accept();
        return true;
    }
    if (event.button() == Qt::LeftButton && m_calipers->isPressingIndicator(event.position()))
    {
        // An indicator's press keeps the rotation decision: a drag from it rotates (Java's).
        m_press.calipers = true;
        event.accept();
        return true;
    }
    if (m_press.rotating)
    {
        event.accept();
        return true;
    }
    return false;
}

bool RocketPanel::figureMoved(QMouseEvent& event)
{
    if (event.buttons() == Qt::NoButton)
    {
        // mouseMoved(): the calipers' hover (in snap mode the target under the mouse), then the
        // cursor.
        if (m_calipers->isSnapModeActive())
        {
            m_calipers->handleSnapModeMouseMoved(event.position());
        }
        else
        {
            m_calipers->handleMouseMoved(event.position());
        }
        updateCursor();
        return false;
    }
    if (m_press.button == Qt::NoButton)
    {
        return false;
    }
    const QPoint position = viewportPosition(event);
    if ((position - m_press.viewportPosition).manhattanLength() >=
        QApplication::startDragDistance())
    {
        m_press.moved = true;
    }
    // In snap mode, disable rotation dragging.
    if (m_calipers->isSnapModeActive())
    {
        event.accept();
        return true;
    }
    // A caliper's drag takes the move. One that moved the line is no click, however short (AWT
    // sends no mouseClicked after a drag), so its release selects nothing: a still press and
    // release on a line still is a click (Java's).
    if (m_calipers->handleMouseDragged(event.position(),
                                       event.modifiers().testFlag(Qt::ShiftModifier)))
    {
        if (position != m_press.viewportPosition)
        {
            m_press.moved = true;
        }
        event.accept();
        return true;
    }
    if (!m_press.rotating)
    {
        return false;
    }
    event.accept();
    // handleMouseDragged(): nothing while the lock is on.
    if (!m_rotation->isDragRotationLocked())
    {
        const int dy = position.y() - m_press.viewportPosition.y();
        m_figure->setRotation(dragRotation(m_press.originalRotation, dy, m_scrollArea->height(),
                                           event.modifiers().testFlag(Qt::ShiftModifier)));
    }
    return true;
}

bool RocketPanel::figureReleased(QMouseEvent& event)
{
    // mouseReleased(): every release ends a caliper's drag.
    m_calipers->handleMouseReleased();
    if (m_press.button == Qt::NoButton || event.button() != m_press.button)
    {
        return false;
    }
    const Press press   = m_press;
    m_press             = Press{};
    const bool snapMode = m_calipers->isSnapModeActive();
    if (!press.moved)
    {
        if (snapMode)
        {
            // Try to snap, but don't process normal click behavior in snap mode.
            m_calipers->handleSnapModeMouseClicked(event.position());
        }
        else if (!m_calipers->handleIndicatorClick(event.position()))
        {
            click(press.button, press.doubleClick ? 2 : 1, event.modifiers(), event.position(),
                  event.globalPosition().toPoint());
        }
    }
    if (press.rotating || press.calipers)
    {
        event.accept();
        return true;
    }
    return false;
}

QPoint RocketPanel::viewportPosition(const QMouseEvent& event) const
{
    return m_figure->mapToParent(event.position().toPoint());
}

void RocketPanel::click(Qt::MouseButton button, int clickCount, Qt::KeyboardModifiers modifiers,
                        QPointF pixel, QPoint globalPosition)
{
    // handleMouseClick(): the components at the point, the topmost first.
    const std::vector<RocketComponent*> clicked   = m_figure->componentsAt(pixel);
    DocumentSelectionModel*             selection = m_selection.data();
    if (selection == nullptr)
    {
        return;
    }
    if (clicked.empty())
    {
        selection->clearComponentSelection();
        return;
    }
    componentClicked(clicked, button, clickCount, modifiers, globalPosition);
}

void RocketPanel::componentClicked(const std::vector<RocketComponent*>& clicked,
                                   Qt::MouseButton button, int clickCount,
                                   Qt::KeyboardModifiers modifiers, QPoint globalPosition)
{
    // handleComponentMouseClick().
    if (button == Qt::RightButton)
    {
        popupClick(clicked, globalPosition);
        return;
    }
    if (button != Qt::LeftButton)
    {
        return;
    }
    // GUIUtil.isMenuShortcutDown(): Qt's Control is the Command key on macOS.
    const bool multiple = isMultipleSelection(modifiers);
    if (clickCount >= 2)
    {
        doubleClick(clicked, multiple);
    }
    else
    {
        singleClick(clicked, multiple);
    }
}

void RocketPanel::sceneClicked(const View3DClick& click)
{
    // figure3d's ComponentSelectionListener: handleComponentMouseClick() with what the click
    // picked (O-M6-20).
    if (DocumentSelectionModel* const selection = m_selection.data(); selection != nullptr)
    {
        if (click.componentId.has_value())
        {
            // OpenRocket bug 119: the rules get the one component picked, found by its id (gone
            // since, the click does nothing). Java hands them every component of the scene's
            // selection after Scene.updateSelection() changed it, so that a Shift+click on a
            // selected component of a multi-selection removed another one, clicked[0], from the
            // tree (RocketPanel.java:1413-1420).
            RocketComponent* const component =
                m_document->getRocket().findComponent(*click.componentId);
            if (component != nullptr)
            {
                componentClicked({component}, click.button, click.clickCount, click.modifiers,
                                 click.globalPosition);
            }
        }
        else if (click.objectId.has_value() || click.button != Qt::LeftButton ||
                 !isMultipleSelection(click.modifiers))
        {
            // Nothing clicked (handlePrimaryComponentClick(), handleComponentPopupTrigger()), or
            // an object of no component (a light visualizer's sun), which takes the 2D figure's
            // rule for a click on nothing whatever the modifiers (a deviation: Java's Shift (Cmd
            // on macOS) left click on a sun hands the rules the components still selected and
            // takes the first of them out of the tree, the mechanism of bug 119, and its Meta
            // left click on Linux and Windows keeps the tree's selection; RocketPanel.h). A
            // multi-select left click on nothing changes nothing: Java's Scene.updateSelection()
            // reports no change, so its listeners hear nothing then.
            selection->clearComponentSelection();
        }
    }
    // OpenRocket bug 120: the 3D view's outline is the tree's highlight again, also when the
    // rules changed nothing. Java's Scene.updateSelection() had reduced the scene's selection to
    // the component clicked inside a multi-selection, which RocketPanel.java:1432-1437 leaves
    // in the tree, so the outline showed the one component while the tree kept them all.
    if (m_view3D != nullptr)
    {
        m_view3D->setHighlightedComponents(m_highlightedIds);
    }
}

void RocketPanel::singleClick(const std::vector<RocketComponent*>& clicked, bool multiple)
{
    DocumentSelectionModel&             selection = *m_selection;
    const std::vector<RocketComponent*> selected  = selection.selectedComponents();
    if (!multiple)
    {
        // Select the first clicked component, unless it is selected already.
        if (!holds(selected, clicked.front()))
        {
            selection.setSelectedComponent(*clicked.front());
        }
        return;
    }
    // Add the first clicked component that is not selected; when all are, take the first out.
    std::vector<RocketComponent*> paths      = selected;
    const auto                    unselected = std::ranges::find_if(
        clicked,
        [&selected](const RocketComponent* component) { return !holds(selected, component); });
    if (unselected != clicked.end())
    {
        paths.push_back(*unselected);
    }
    else
    {
        std::erase(paths, clicked.front());
    }
    selection.setSelectedComponents(paths);
}

void RocketPanel::doubleClick(const std::vector<RocketComponent*>& clicked, bool multiple)
{
    DocumentSelectionModel&             selection = *m_selection;
    const std::vector<RocketComponent*> selected  = selection.selectedComponents();
    if (!selected.empty() && multiple)
    {
        // A multi-edit: the last selected component, or the first clicked one that is not
        // selected, which joins the selection; the rest of the selection are the others.
        std::vector<RocketComponent*> current    = selected;
        RocketComponent*              component  = selected.back();
        const auto                    unselected = std::ranges::find_if(
            clicked, [&selected](const RocketComponent* c) { return !holds(selected, c); });
        if (unselected != clicked.end())
        {
            current.push_back(*unselected);
            selection.setSelectedComponents(current);
            current   = selection.selectedComponents();
            component = *unselected;
        }
        std::vector<RocketComponent*> others;
        std::ranges::copy_if(current, std::back_inserter(others),
                             [component](const RocketComponent* c) { return c != component; });
        Q_EMIT editRequested(component, others);
        return;
    }
    // A double-click on a component that was not selected only selects it; on a selected one,
    // the selection becomes that component alone and its dialog is asked for.
    RocketComponent* first       = clicked.front();
    const bool       wasSelected = holds(selected, first);
    selection.setSelectedComponent(*first);
    if (wasSelected)
    {
        Q_EMIT editRequested(first, {});
    }
}

void RocketPanel::popupClick(const std::vector<RocketComponent*>& clicked, QPoint globalPosition)
{
    DocumentSelectionModel&             selection       = *m_selection;
    const std::vector<RocketComponent*> selected        = selection.selectedComponents();
    const bool                          clickedSelected = std::ranges::any_of(
        clicked, [&selected](const RocketComponent* c) { return holds(selected, c); });
    if (!clickedSelected)
    {
        // The user's decision U4: the topmost clicked component. OpenRocket selects each clicked
        // one in turn and so ends on the last, the lowest (the body tube under an inner tube).
        selection.setSelectedComponent(*clicked.front());
    }
    Q_EMIT componentPopupRequested(globalPosition);
}

}  // namespace QtRocket::Gui

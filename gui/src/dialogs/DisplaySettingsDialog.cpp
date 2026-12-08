#include "QtRocket/gui/dialogs/DisplaySettingsDialog.h"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <initializer_list>
#include <optional>
#include <string_view>
#include <type_traits>
#include <variant>

#include <QCheckBox>
#include <QColor>
#include <QComboBox>
#include <QDialog>
#include <QGridLayout>
#include <QGroupBox>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QPointer>
#include <QPushButton>
#include <QString>
#include <QStringList>
#include <QTabWidget>
#include <QVBoxLayout>
#include <QVariant>
#include <QWidget>
#include <Qt>
#include <QtContainerFwd>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/events/DocumentChangeEvent.h"
#include "QtRocket/figure3d/GraphicsQualitySettings.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/View3DPreferences.h"
#include "QtRocket/figure3d/VisualEffectsSettings.h"
#include "QtRocket/gui/dialogs/GraphicsPreferencesPanel.h"
#include "QtRocket/gui/dialogs/ModalDialog.h"
#include "QtRocket/gui/figure/DesignViewColors.h"
#include "QtRocket/gui/figure/RocketPanel.h"
#include "QtRocket/gui/figure3d/View3D.h"
#include "QtRocket/gui/util/ColorConversion.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/Icons.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/ColorChooserButton.h"
#include "QtRocket/preferences/DocumentPreferences.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

namespace
{

using Item  = DesignViewColors::Item;
using Check = DisplaySettingsDialog::Check;

/// The index of @p item in the rows and the originals: its place in kColorItems (an item without
/// a row is a BugError).
[[nodiscard]] std::size_t indexOf(Item item)
{
    // By index: an iterator of std::array is a pointer here and a class under MSVC.
    for (std::size_t index = 0; index < DisplaySettingsDialog::kColorItems.size(); ++index)
    {
        if (DisplaySettingsDialog::kColorItems.at(index) == item)
        {
            return index;
        }
    }
    bug("the display settings have no row for this colour");
}

/// The index of @p check in the check boxes and the values shown: its place in kChecks.
[[nodiscard]] std::size_t indexOf(Check check)
{
    for (std::size_t index = 0; index < DisplaySettingsDialog::kChecks.size(); ++index)
    {
        if (DisplaySettingsDialog::kChecks.at(index) == check)
        {
            return index;
        }
    }
    bug("the display settings have no such check box");
}

/// The keys Cancel puts back, in the order of the originals: the colours' (kColorItems), then
/// the 3D values' (kDocument3DKeys).
[[nodiscard]] std::string_view restoredKeyAt(std::size_t index)
{
    if (index < DisplaySettingsDialog::kColorItems.size())
    {
        return DesignViewColors::documentKey(DisplaySettingsDialog::kColorItems.at(index));
    }
    return DisplaySettingsDialog::kDocument3DKeys.at(index -
                                                     DisplaySettingsDialog::kColorItems.size());
}

/// Whether @p first and @p second are the same colour without their alpha (as the preferences
/// store a colour: "R,G,B").
[[nodiscard]] bool sameOpaqueColor(const QColor& first, const QColor& second) noexcept
{
    return first.rgb() == second.rgb();
}

/// The theme's colour of @p item: UITheme.getColor(UITheme.Keys.BACKGROUND or TEXT), the factory
/// default.
[[nodiscard]] QColor themeColorOf(Item item)
{
    return DesignViewColors::themeColor(item, QGuiApplication::palette());
}

/// The stored value @p value under @p key of @p preferences again, or no value under it for
/// nullopt.
void restoreStoredValue(DocumentPreferences& preferences, std::string_view key,
                        const std::optional<DocumentPreferences::Value>& value)
{
    if (!value.has_value())
    {
        preferences.removePreference(key);
        return;
    }
    std::visit(
        [&preferences, key](const auto& stored) {
            using Stored = std::decay_t<decltype(stored)>;
            if constexpr (std::is_same_v<Stored, bool>)
            {
                preferences.putBoolean(key, stored);
            }
            else if constexpr (std::is_same_v<Stored, int>)
            {
                preferences.putInt(key, stored);
            }
            else if constexpr (std::is_same_v<Stored, double>)
            {
                preferences.putDouble(key, stored);
            }
            else
            {
                preferences.putString(key, stored);
            }
        },
        *value);
}

/// The preferences of @p preferences but the values the dialog sets and Cancel puts back (the
/// colours' keys and kDocument3DKeys).
[[nodiscard]] DocumentPreferences::Map otherPreferencesOf(const DocumentPreferences& preferences)
{
    DocumentPreferences::Map others = preferences.preferences();
    for (std::size_t index = 0; index < DisplaySettingsDialog::kColorItems.size() +
                                            DisplaySettingsDialog::kDocument3DKeys.size();
         ++index)
    {
        const auto found = others.find(restoredKeyAt(index));
        if (found != others.end())
        {
            others.erase(found);
        }
    }
    return others;
}

/// The texts of @p item's row: its label and its tooltip.
struct RowTexts
{
    QString label;
    QString toolTip;
};

[[nodiscard]] RowTexts rowTexts(Item item)
{
    switch (item)
    {
        case Item::BACKGROUND_2D:
            return {//: RocketPanel.dlg.displaySettings.2DBackground
                    .label = DisplaySettingsDialog::tr("2D View Background:"),
                    //: RocketPanel.dlg.displaySettings.2DBackground.ttip
                    .toolTip = DisplaySettingsDialog::tr(
                        "Set the background color used in the 2D design view.")};
        case Item::TEXT_2D:
            return {//: RocketPanel.dlg.displaySettings.2DTextColor
                    .label = DisplaySettingsDialog::tr("2D View Text Color:"),
                    //: RocketPanel.dlg.displaySettings.2DTextColor.ttip
                    .toolTip = DisplaySettingsDialog::tr(
                        "Set the text and measurement color used in the 2D design view.")};
        case Item::BACKGROUND_3D:
            return {//: RocketPanel.dlg.displaySettings.3DBackground
                    .label = DisplaySettingsDialog::tr("3D View Background:"),
                    //: RocketPanel.dlg.displaySettings.3DBackground.ttip
                    .toolTip = DisplaySettingsDialog::tr(
                        "Set the background color used in the 3D design view.")};
        case Item::TEXT_3D:
            return {//: RocketPanel.dlg.displaySettings.3DTextColor
                    .label = DisplaySettingsDialog::tr("3D View Text Color:"),
                    //: RocketPanel.dlg.displaySettings.3DTextColor.ttip
                    .toolTip = DisplaySettingsDialog::tr(
                        "Set the text and measurement color used in the 3D design view.")};
    }
    QTROCKET_UNREACHABLE();
}

/// The object names of @p item's row, Java's fields and locals: the label, the colour button and
/// the reset button.
struct RowNames
{
    QString label;
    QString color;
    QString reset;
};

[[nodiscard]] RowNames rowNames(Item item)
{
    switch (item)
    {
        case Item::BACKGROUND_2D:
            return {.label = QStringLiteral("label2D"),
                    .color = QStringLiteral("color2DButton"),
                    .reset = QStringLiteral("reset2DBgButton")};
        case Item::TEXT_2D:
            return {.label = QStringLiteral("label2DText"),
                    .color = QStringLiteral("textColor2DButton"),
                    .reset = QStringLiteral("reset2DTextButton")};
        case Item::BACKGROUND_3D:
            return {.label = QStringLiteral("label3D"),
                    .color = QStringLiteral("color3DButton"),
                    .reset = QStringLiteral("reset3DBgButton")};
        case Item::TEXT_3D:
            return {.label = QStringLiteral("label3DText"),
                    .color = QStringLiteral("textColor3DButton"),
                    .reset = QStringLiteral("reset3DTextButton")};
    }
    QTROCKET_UNREACHABLE();
}

/// The texts and the object name of the check box @p check (Java's field).
struct CheckTexts
{
    QString text;
    QString toolTip;
    QString name;
};

[[nodiscard]] CheckTexts checkTexts(Check check)
{
    switch (check)
    {
        case Check::RENDER_SHADOWS:
            return {//: RocketPanel.dlg.displaySettings.rendering.shadows
                    .text = DisplaySettingsDialog::tr("Render shadows"),
                    //: RocketPanel.dlg.displaySettings.rendering.shadows.ttip
                    .toolTip = DisplaySettingsDialog::tr("Enable dynamic shadows in the 3D view."),
                    .name    = QStringLiteral("renderShadowsCheckBox")};
        case Check::AMBIENT_OCCLUSION:
            return {//: RocketPanel.dlg.displaySettings.rendering.ambientOcclusion
                    .text = DisplaySettingsDialog::tr("Ambient occlusion"),
                    //: RocketPanel.dlg.displaySettings.rendering.ambientOcclusion.ttip
                    .toolTip = DisplaySettingsDialog::tr(
                        "Add contact shadowing in creases and tight spaces."),
                    .name = QStringLiteral("ambientOcclusionCheckBox")};
        case Check::ROUGHNESS:
            return {//: RocketPanel.dlg.displaySettings.rendering.roughness
                    .text = DisplaySettingsDialog::tr("Surface roughness"),
                    //: RocketPanel.dlg.displaySettings.rendering.roughness.ttip
                    .toolTip =
                        DisplaySettingsDialog::tr("Enable procedural surface roughness shading."),
                    .name = QStringLiteral("roughnessCheckBox")};
        case Check::ORIGIN_AXES:
            return {
                //: RocketPanel.dlg.displaySettings.advanced.originAxes
                .text = DisplaySettingsDialog::tr("Show origin axes"),
                //: RocketPanel.dlg.displaySettings.advanced.originAxes.ttip
                .toolTip = DisplaySettingsDialog::tr("Show the world origin axes in the 3D view."),
                .name    = QStringLiteral("originAxesCheckBox")};
        case Check::LIGHT_VISUALIZERS:
            return {//: RocketPanel.dlg.displaySettings.advanced.lightVisualizers
                    .text = DisplaySettingsDialog::tr("Show light visualizers"),
                    //: RocketPanel.dlg.displaySettings.advanced.lightVisualizers.ttip
                    .toolTip = DisplaySettingsDialog::tr(
                        "Show helper visuals for the active scene lights."),
                    .name = QStringLiteral("lightVisualizersCheckBox")};
        case Check::CAMERA_POINT_OF_INTEREST:
            return {//: RocketPanel.dlg.displaySettings.advanced.cameraPointOfInterest
                    .text = DisplaySettingsDialog::tr("Show rotation pivot"),
                    //: RocketPanel.dlg.displaySettings.advanced.cameraPointOfInterest.ttip
                    .toolTip = DisplaySettingsDialog::tr(
                        "Show the pivot used by dragging: the rocket rotation pivot when rotating "
                        "the rocket, or the camera orbit pivot when orbiting the camera."),
                    .name = QStringLiteral("cameraPointOfInterestCheckBox")};
        case Check::ROTATE_ROCKET_ON_DRAG:
            return {//: RocketPanel.dlg.displaySettings.advanced.rotateRocketOnDrag
                    .text = DisplaySettingsDialog::tr("Rotate rocket when dragging"),
                    //: RocketPanel.dlg.displaySettings.advanced.rotateRocketOnDrag.ttip
                    .toolTip = DisplaySettingsDialog::tr(
                        "Dragging rotates the rocket instead of orbiting the camera."),
                    .name = QStringLiteral("rotateRocketOnDragCheckBox")};
        case Check::SCALE_CARETS:
            return {//: RocketPanel.dlg.displaySettings.advanced.scaleCarets
                    .text = DisplaySettingsDialog::tr("Scale carets with view"),
                    //: RocketPanel.dlg.displaySettings.advanced.scaleCarets.ttip
                    .toolTip =
                        DisplaySettingsDialog::tr("Keep CG and CP carets readable while zooming."),
                    .name = QStringLiteral("scaleCaretsCheckBox")};
    }
    QTROCKET_UNREACHABLE();
}

/// The value of @p check in @p values (the field Figure3DPreferences.Values gives it).
[[nodiscard]] bool valueOf(const View3DPreferences::Values& values, Check check)
{
    switch (check)
    {
        case Check::RENDER_SHADOWS:
            return values.shadowsEnabled;
        case Check::AMBIENT_OCCLUSION:
            return values.ambientOcclusionEnabled;
        case Check::ROUGHNESS:
            return values.roughnessBumpEnabled;
        case Check::ORIGIN_AXES:
            return values.originAxesVisible;
        case Check::LIGHT_VISUALIZERS:
            return values.lightVisualizersVisible;
        case Check::CAMERA_POINT_OF_INTEREST:
            return values.cameraPointOfInterestVisible;
        case Check::ROTATE_ROCKET_ON_DRAG:
            return values.rotateRocketOnDrag;
        case Check::SCALE_CARETS:
            return values.caretScaleWithView;
    }
    QTROCKET_UNREACHABLE();
}

/// The value of @p check in the view's configuration @p config (getCurrentShadowsEnabled() ...
/// getCurrentCaretScaleWithView() with a live view).
[[nodiscard]] bool configValueOf(const RenderingConfiguration& config, Check check)
{
    const GraphicsQualitySettings& quality = config.getQuality();
    const VisualEffectsSettings&   effects = config.getVisualEffects();
    switch (check)
    {
        case Check::RENDER_SHADOWS:
            return quality.isShadowsEnabled();
        case Check::AMBIENT_OCCLUSION:
            return quality.isAmbientOcclusionEnabled();
        case Check::ROUGHNESS:
            return quality.isRoughnessBumpEnabled();
        case Check::ORIGIN_AXES:
            return effects.isOriginAxesVisible();
        case Check::LIGHT_VISUALIZERS:
            return effects.areLightVisualizersVisible();
        case Check::CAMERA_POINT_OF_INTEREST:
            return effects.isCameraPointOfInterestVisible();
        case Check::ROTATE_ROCKET_ON_DRAG:
            return effects.isRotateRocketOnDrag();
        case Check::SCALE_CARETS:
            return effects.isCaretScaleWithView();
    }
    QTROCKET_UNREACHABLE();
}

/// Sets @p check's value @p value in the view's configuration @p config (the check boxes'
/// listeners: getQuality().setShadowsEnabled() ... getVisualEffects().setCaretScaleWithView()).
void setConfigValue(RenderingConfiguration& config, Check check, bool value)
{
    GraphicsQualitySettings& quality = config.getQuality();
    VisualEffectsSettings&   effects = config.getVisualEffects();
    switch (check)
    {
        case Check::RENDER_SHADOWS:
            quality.setShadowsEnabled(value);
            return;
        case Check::AMBIENT_OCCLUSION:
            quality.setAmbientOcclusionEnabled(value);
            return;
        case Check::ROUGHNESS:
            quality.setRoughnessBumpEnabled(value);
            return;
        case Check::ORIGIN_AXES:
            effects.setOriginAxesVisible(value);
            return;
        case Check::LIGHT_VISUALIZERS:
            effects.setLightVisualizersVisible(value);
            return;
        case Check::CAMERA_POINT_OF_INTEREST:
            effects.setCameraPointOfInterestVisible(value);
            return;
        case Check::ROTATE_ROCKET_ON_DRAG:
            effects.setRotateRocketOnDrag(value);
            return;
        case Check::SCALE_CARETS:
            effects.setCaretScaleWithView(value);
            return;
    }
    QTROCKET_UNREACHABLE();
}

/// The place of @p quality in the combo box (kRenderQualities).
[[nodiscard]] int comboIndexOf(RenderQuality quality)
{
    for (std::size_t index = 0; index < DisplaySettingsDialog::kRenderQualities.size(); ++index)
    {
        if (DisplaySettingsDialog::kRenderQualities.at(index) == quality)
        {
            return static_cast<int>(index);
        }
    }
    bug("the display settings have no such level of detail");
}

/// The 3D colours of @p panel's document and of @p preferences into the panel's 3D view, if it
/// has one (the 3D halves of Java's RocketPanel.updateBackgroundColors() and updateTextColors():
/// figure3d.setCustomBackgroundColor(), setCustomTextColor(), none for the theme's).
void apply3DColors(const RocketPanel& panel, const Preferences& preferences)
{
    View3D* const view = panel.view3D();
    if (view == nullptr)
    {
        return;
    }
    const DocumentPreferences& document = panel.document().getDocumentPreferences();
    view->setCustomBackgroundColor(
        DesignViewColors::customColor(document, preferences, Item::BACKGROUND_3D)
            .value_or(QColor()));
    view->setCustomTextColor(
        DesignViewColors::customColor(document, preferences, Item::TEXT_3D).value_or(QColor()));
}

/// The live hint of @p parent, named @p name ("Open a 3D view to adjust live rendering
/// settings.").
[[nodiscard]] QLabel* makeLiveHint(QWidget& parent, const QString& name)
{
    //: RocketPanel.dlg.displaySettings.rendering.liveHint
    auto* hint = makeChild<QLabel>(
        &parent, DisplaySettingsDialog::tr("Open a 3D view to adjust live rendering settings."));
    hint->setObjectName(name);
    return hint;
}

/// A button of the dialog that Return does not press (only OK, the default button, takes it).
void makeNoAutoDefault(QPushButton& button)
{
    button.setAutoDefault(false);
    button.setDefault(false);
}

}  // namespace

DisplaySettingsDialog::DisplaySettingsDialog(RocketPanel& panel, const GuiServices& services,
                                             QWidget* parent)
  : QDialog(parent),
    m_services(services),
    m_document(&panel.document()),
    m_panel(&panel),
    m_originallySaved(panel.document().isSaved()),
    m_live(liveView() != nullptr),
    m_tabs(makeChild<QTabWidget>(this)),
    m_generalPanel(makeChild<QWidget>(this)),
    m_advancedPanel(makeChild<QWidget>(this))
{
    setObjectName(QStringLiteral("displaySettingsDialog"));
    //: RocketPanel.dlg.displaySettings.title
    setWindowTitle(tr("Design View Display Settings"));
    // Dialog.ModalityType.APPLICATION_MODAL.
    setWindowModality(Qt::ApplicationModal);

    // The colours and the 3D values as stored now (docPreferences.getColor(..., null),
    // Figure3DPreferences.load(docPreferences, prefs)): what Cancel puts back.
    for (std::size_t index = 0; index < kRestoredKeyCount; ++index)
    {
        const DocumentPreferences::DocumentPreference* const stored =
            documentPreferences().find(restoredKeyAt(index));
        if (stored != nullptr)
        {
            m_originals.at(index) = stored->value();
        }
    }
    // What the 3D settings show (getCurrentRenderQuality() ... getCurrentCaretScaleWithView()):
    // the live view's configuration, else the document's values (the application's where it
    // holds none).
    if (const View3D* const view = liveView(); view != nullptr)
    {
        const RenderingConfiguration& config = *view->renderingConfiguration();
        m_shown3D.quality                    = config.getQuality().getQuality();
        for (const Check check : kChecks)
        {
            m_shown3D.checks.at(indexOf(check)) = configValueOf(config, check);
        }
    }
    else
    {
        const View3DPreferences::Values values =
            View3DPreferences::load(documentPreferences(), m_services.preferences());
        m_shown3D.quality = values.renderQuality;
        for (const Check check : kChecks)
        {
            m_shown3D.checks.at(indexOf(check)) = valueOf(values, check);
        }
    }
    // What Cancel does not put back (a lost change found while porting, below).
    m_otherPreferences = otherPreferencesOf(documentPreferences());
    // A change found while porting that OpenRocket loses: a change from outside the dialog while
    // it is open (the decal file watcher polls on during its event loop: a decal image saved in
    // its editor changes the components that show it) leaves the design unsaved after a Cancel.
    m_documentChanges = m_document->documentChanged().connect(
        [this](const DocumentChangeEvent& event) { documentChanged(event); });

    // MigLayout("fill, ins 15", "[grow]", "[grow][]"): the tabs take the room ("grow, wrap").
    auto* layout = makeChild<QVBoxLayout>(this);
    layout->setContentsMargins(kInsets, kInsets, kInsets, kInsets);
    layout->setSpacing(kRelatedGap);
    m_tabs->setObjectName(QStringLiteral("tabbedPane"));
    layout->addWidget(m_tabs, 1);

    // The General tab, MigLayout("fill, ins 10", "[][grow][]"): label, colour button ("growx"),
    // reset button; a row each ("wrap"; the 2D text's and the 3D text's "wrap para"), then the
    // "3D Rendering" box ("span 3, growx, wrap para").
    m_generalPanel->setObjectName(QStringLiteral("generalPanel"));
    auto* grid = makeChild<QGridLayout>(m_generalPanel);
    grid->setContentsMargins(kTabInsets, kTabInsets, kTabInsets, kTabInsets);
    grid->setHorizontalSpacing(kRelatedGap);
    grid->setVerticalSpacing(kRelatedGap);
    grid->setColumnStretch(1, 1);
    int gridRow = 0;
    // A paragraph gap after the row above: an empty row (which takes no spacing of its own) the
    // paragraph gap less the related gap high.
    const auto paragraph = [grid, &gridRow] {
        grid->setRowMinimumHeight(gridRow, kParagraphGap - kRelatedGap);
        ++gridRow;
    };
    for (const Item item : kColorItems)
    {
        makeRow(*grid, item, gridRow);
        ++gridRow;
        if (item == Item::TEXT_2D || item == Item::TEXT_3D)
        {
            paragraph();
        }
    }
    makeRenderingPanel();
    grid->addWidget(m_renderingPanel, gridRow, 0, 1, 3);
    ++gridRow;
    // "wrap para", then the rows keep to the top ("fill" without a growing row).
    grid->setRowMinimumHeight(gridRow, kParagraphGap - kRelatedGap);
    grid->setRowStretch(gridRow, 1);
    //: RocketPanel.dlg.displaySettings.generalTab
    m_tabs->addTab(m_generalPanel, tr("General"));

    // The Advanced tab, MigLayout("fillx, ins 10", "[grow]").
    m_advancedPanel->setObjectName(QStringLiteral("advancedPanel"));
    makeAdvancedPanel();
    //: RocketPanel.dlg.displaySettings.advancedTab
    m_tabs->addTab(m_advancedPanel, tr("Advanced"));

    // The buttons' row: "split 3, right", OK and Cancel each "gap para".
    auto* buttonPanel = makeChild<QWidget>(this);
    buttonPanel->setObjectName(QStringLiteral("buttonPanel"));
    auto* buttons = makeChild<QHBoxLayout>(buttonPanel);
    buttons->setContentsMargins(0, 0, 0, 0);
    buttons->setSpacing(0);
    buttons->addStretch(1);
    //: RocketPanel.btn.saveAsDefault
    m_saveAsDefault = makeChild<QPushButton>(buttonPanel, tr("Save as Default"));
    m_saveAsDefault->setObjectName(QStringLiteral("saveAsDefaultButton"));
    //: RocketPanel.btn.saveAsDefault.ttip
    m_saveAsDefault->setToolTip(tr("Save current settings as default for new designs"));
    makeNoAutoDefault(*m_saveAsDefault);
    buttons->addWidget(m_saveAsDefault);
    buttons->addSpacing(kParagraphGap);
    //: button.ok
    m_ok = makeChild<QPushButton>(buttonPanel, tr("OK"));
    m_ok->setObjectName(QStringLiteral("okButton"));
    makeNoAutoDefault(*m_ok);
    // GUIUtil.setDisposableDialogOptions(this, okButton): OK is the default button.
    m_ok->setDefault(true);
    buttons->addWidget(m_ok);
    buttons->addSpacing(kParagraphGap);
    //: button.cancel
    m_cancel = makeChild<QPushButton>(buttonPanel, tr("Cancel"));
    m_cancel->setObjectName(QStringLiteral("cancelButton"));
    makeNoAutoDefault(*m_cancel);
    buttons->addWidget(m_cancel);
    layout->addWidget(buttonPanel);

    connect(m_saveAsDefault, &QPushButton::clicked, this,
            guarded([this] { handleSaveAsDefault(); }, QStringLiteral("saveAsDefaultButton")));
    connect(m_ok, &QPushButton::clicked, this,
            guarded([this] { ok(); }, QStringLiteral("okButton")));
    connect(m_cancel, &QPushButton::clicked, this,
            guarded([this] { cancel(); }, QStringLiteral("cancelButton")));
}

DisplaySettingsDialog::~DisplaySettingsDialog() = default;

void DisplaySettingsDialog::showDialog(QWidget* parent, RocketPanel& panel,
                                       const GuiServices& services)
{
    // new DisplaySettingsDialog(windowAncestor, this).setVisible(true), made for the call so that
    // the window closed while it is open takes it along.
    const QPointer<RocketPanel> alive(&panel);
    {
        ModalDialog<DisplaySettingsDialog> dialog(parent, panel, services);
        dialog.exec();
    }
    // Then updateBackgroundColors(), updateTextColors() and updateFigures().
    if (RocketPanel* const shown = alive.data(); shown != nullptr)
    {
        shown->updateBackgroundColors();
        shown->updateTextColors();
        apply3DColors(*shown, services.preferences());
        shown->updateFigures();
    }
}

QLabel& DisplaySettingsDialog::label(DesignViewColors::Item item) const
{
    return *row(item).label;
}

ColorChooserButton& DisplaySettingsDialog::colorButton(DesignViewColors::Item item) const
{
    return *row(item).color;
}

QPushButton& DisplaySettingsDialog::resetButton(DesignViewColors::Item item) const
{
    return *row(item).reset;
}

QCheckBox& DisplaySettingsDialog::checkBox(Check check) const
{
    return *m_checks.at(indexOf(check));
}

RenderQuality DisplaySettingsDialog::selectedRenderQuality() const
{
    // getSelectedRenderQuality(): the item chosen, else the application's default.
    const int index = m_quality->currentIndex();
    if (index < 0 || static_cast<std::size_t>(index) >= kRenderQualities.size())
    {
        return View3DPreferences::getDefaultRenderQuality(m_services.preferences());
    }
    return kRenderQualities.at(static_cast<std::size_t>(index));
}

bool DisplaySettingsDialog::isChecked(Check check) const
{
    return checkBox(check).isChecked();
}

View3DPreferences::Values DisplaySettingsDialog::selected3DValues() const
{
    const Preferences& preferences = m_services.preferences();
    return {.renderQuality                = selectedRenderQuality(),
            .antiAliasingEnabled          = View3DPreferences::isAntiAliasingEnabled(preferences),
            .msaaEnabled                  = View3DPreferences::isMsaaEnabled(preferences),
            .shadowsEnabled               = isChecked(Check::RENDER_SHADOWS),
            .ambientOcclusionEnabled      = isChecked(Check::AMBIENT_OCCLUSION),
            .roughnessBumpEnabled         = isChecked(Check::ROUGHNESS),
            .originAxesVisible            = isChecked(Check::ORIGIN_AXES),
            .lightVisualizersVisible      = isChecked(Check::LIGHT_VISUALIZERS),
            .cameraPointOfInterestVisible = isChecked(Check::CAMERA_POINT_OF_INTEREST),
            .rotateRocketOnDrag           = isChecked(Check::ROTATE_ROCKET_ON_DRAG),
            .dragRotationSensitivity = View3DPreferences::getDragRotationSensitivity(preferences),
            .caretScaleWithView      = isChecked(Check::SCALE_CARETS)};
}

QColor DisplaySettingsDialog::colorWithoutDocumentColor(DesignViewColors::Item item) const
{
    // getEffectiveColor(null, the application's default, the theme's).
    return DesignViewColors::applicationDefault(m_services.preferences(), item)
        .value_or(themeColorOf(item));
}

bool DisplaySettingsDialog::areSettingsAtDefault() const
{
    // The four colours, then the nine 3D values against Figure3DPreferences.load(prefs).
    const bool                      colors   = std::ranges::all_of(kColorItems, [this](Item item) {
        return sameOpaqueColor(row(item).color->selectedColor(), colorWithoutDocumentColor(item));
    });
    const View3DPreferences::Values defaults = View3DPreferences::load(m_services.preferences());
    return colors && selectedRenderQuality() == defaults.renderQuality &&
           std::ranges::all_of(kChecks, [this, &defaults](Check check) {
               return isChecked(check) == valueOf(defaults, check);
           });
}

void DisplaySettingsDialog::colorChosen(DesignViewColors::Item item, const QColor& color)
{
    // saveColorIfDifferent(), with OpenRocket bug 92 fixed: Java stored the colour unless it was
    // the theme's, so with an application default the theme's own colour stored nothing and the
    // view showed the application's default instead of the colour chosen. Here the document
    // keeps its colour unless it is the one the view shows without it.
    DocumentPreferences&   preferences = documentPreferences();
    const std::string_view key         = DesignViewColors::documentKey(item);
    if (sameOpaqueColor(color, colorWithoutDocumentColor(item)))
    {
        preferences.putColor(key, std::nullopt);
    }
    else
    {
        preferences.putColor(key, ColorConversion::fromQColor(color));
    }
    updateResetButton(item);
    m_defaultStateClicks = 0;
    updateView();
}

void DisplaySettingsDialog::resetColor(DesignViewColors::Item item)
{
    // OpenRocket bug 91: Java's reset showed the theme's colour (forceUpdateView()) while the
    // view, once the dialog had closed, showed the application's default. Here the reset removes
    // the document's colour, and the button and the view show the colour without one at once.
    documentPreferences().putColor(DesignViewColors::documentKey(item), std::nullopt);
    row(item).color->setSelectedColor(colorWithoutDocumentColor(item));
    updateResetButton(item);
    m_defaultStateClicks = 0;
    updateView();
}

void DisplaySettingsDialog::handleSaveAsDefault()
{
    UserPrompts& prompts = m_services.prompts();
    // Check if settings are already at defaults (easter egg)
    if (areSettingsAtDefault())
    {
        ++m_defaultStateClicks;
        const QString text =
            m_defaultStateClicks >= kFunnyClickCount
                //: RocketPanel.dlg.saveAsDefault.alreadyDefault.funny
                ? tr("Your settings are already at default. Are you testing if something will "
                     "happen if you keep pressing this button? Well, it worked!")
                //: RocketPanel.dlg.saveAsDefault.alreadyDefault.message
                : tr("Your current settings are already at their default values.");
        prompts.showMessage(this, {.severity = UserPrompts::Severity::INFORMATION,
                                   //: RocketPanel.dlg.saveAsDefault.alreadyDefault.title
                                   .title = tr("Already Using Defaults"),
                                   .lines = QStringList{text}});
        return;
    }

    const QPointer<DisplaySettingsDialog> self(this);
    const bool                            yes = prompts.askYesNo(
        this, {.severity = UserPrompts::Severity::QUESTION,
               //: RocketPanel.dlg.saveAsDefault.confirm.title
               .title = tr("Save as Default"),
               //: RocketPanel.dlg.saveAsDefault.confirm.message
               .text = tr("Save the current display settings as default for all new designs?")});
    if (self.isNull() || !yes)
    {
        return;
    }
    saveAsDefaults();
    prompts.showMessage(
        this,
        {.severity = UserPrompts::Severity::INFORMATION,
         //: RocketPanel.dlg.saveAsDefault.success.title
         .title = tr("Settings Saved"),
         //: RocketPanel.dlg.saveAsDefault.success.message
         .lines = QStringList{tr("Display settings have been saved as default for new designs.")}});
}

void DisplaySettingsDialog::ok()
{
    // dispose(): the live changes stay.
    accept();
}

void DisplaySettingsDialog::cancel()
{
    if (m_cancelling)
    {
        return;
    }
    m_cancelling = true;
    // Revert live-preview changes before closing. A clean document must remain clean.
    revertLiveSettings();
    // OpenRocket bug 122: Java's Cancel wrote the 3D values back through
    // Figure3DPreferences.saveToDocument(), which removed every one equal to this computer's
    // default; here the colours and the 3D values are put back as they were stored.
    DocumentPreferences& preferences = documentPreferences();
    for (std::size_t index = 0; index < kRestoredKeyCount; ++index)
    {
        restoreStoredValue(preferences, restoredKeyAt(index), m_originals.at(index));
    }
    updateView();
    // Only when nothing but the preview's writes changed the design (isOriginallySaved()).
    if (isOriginallySaved())
    {
        // No document event tells of it: the window renews its title after the dialog
        // (OpenRocket bug 93, WindowManager).
        m_document->setSaved(true);
    }
    QDialog::reject();
}

void DisplaySettingsDialog::reject()
{
    // DO_NOTHING_ON_CLOSE + windowClosing() and Escape (WINDOW_CLOSING): cancelAndDispose(). Qt
    // calls it from the dialog's key and close events, so what the core throws is reported here,
    // as the Cancel button's connection reports it.
    Guard::run([this] { cancel(); }, QStringLiteral("cancelButton"));
}

void DisplaySettingsDialog::makeRow(QGridLayout& grid, DesignViewColors::Item item, int gridRow)
{
    const RowTexts texts = rowTexts(item);
    const RowNames names = rowNames(item);
    Row&           made  = m_rows.at(indexOf(item));

    made.label = makeChild<QLabel>(m_generalPanel, texts.label);
    made.label->setObjectName(names.label);
    made.label->setToolTip(texts.toolTip);
    // "gapright unrel": the unrelated gap after the label, the grid's related gap included.
    made.label->setContentsMargins(0, 0, kUnrelatedGap - kRelatedGap, 0);
    grid.addWidget(made.label, gridRow, 0);

    // getEffectiveColor(): the document's, else the application's default, else the theme's.
    made.color = makeChild<ColorChooserButton>(
        m_generalPanel,
        DesignViewColors::shownColor(documentPreferences(), m_services.preferences(), item,
                                     QGuiApplication::palette()),
        m_services.prompts());
    made.color->setObjectName(names.color);
    made.color->setToolTip(texts.toolTip);
    makeNoAutoDefault(*made.color);
    grid.addWidget(made.color, gridRow, 1);

    made.reset = makeChild<QPushButton>(m_generalPanel);
    made.reset->setObjectName(names.reset);
    made.reset->setIcon(Icons::icon(Icons::Id::RESET));
    //: RocketPanel.btn.reset.ttip
    made.reset->setToolTip(tr("Reset to factory default"));
    makeNoAutoDefault(*made.reset);
    grid.addWidget(made.reset, gridRow, 2);
    updateResetButton(item);

    connect(made.color, &ColorChooserButton::colorChosen, this,
            guarded([this, item](const QColor& color) { colorChosen(item, color); }, names.color));
    connect(made.reset, &QPushButton::clicked, this,
            guarded([this, item] { resetColor(item); }, names.reset));
}

void DisplaySettingsDialog::makeRenderingPanel()
{
    // createRenderingSettingsPanel(): JPanel(MigLayout("fillx, ins 10", "[][grow]")) with a
    // titled border.
    //: RocketPanel.dlg.displaySettings.rendering.title
    m_renderingPanel = makeChild<QGroupBox>(m_generalPanel, tr("3D Rendering"));
    m_renderingPanel->setObjectName(QStringLiteral("renderingPanel"));
    auto* grid = makeChild<QGridLayout>(m_renderingPanel);
    grid->setContentsMargins(kTabInsets, kTabInsets, kTabInsets, kTabInsets);
    grid->setHorizontalSpacing(kRelatedGap);
    grid->setVerticalSpacing(kRelatedGap);
    grid->setColumnStretch(1, 1);
    int gridRow = 0;

    // "Level of detail:" ("gapright unrel") and the combo box ("growx, wrap"), one tooltip.
    //: RocketPanel.dlg.displaySettings.rendering.quality.ttip
    const QString qualityTip = tr("Choose the 3D rendering quality and detail level.");
    //: RocketPanel.dlg.displaySettings.rendering.quality
    m_qualityLabel = makeChild<QLabel>(m_renderingPanel, tr("Level of detail:"));
    m_qualityLabel->setObjectName(QStringLiteral("renderQualityLabel"));
    m_qualityLabel->setToolTip(qualityTip);
    m_qualityLabel->setContentsMargins(0, 0, kUnrelatedGap - kRelatedGap, 0);
    grid->addWidget(m_qualityLabel, gridRow, 0);
    m_quality = makeChild<QComboBox>(m_renderingPanel);
    m_quality->setObjectName(QStringLiteral("renderQualityCombo"));
    for (const RenderQuality quality : kRenderQualities)
    {
        // The renderer's getRenderQualityLabel(): the LevelOfDetail texts.
        m_quality->addItem(GraphicsPreferencesPanel::renderQualityText(quality),
                           QVariant(static_cast<int>(quality)));
    }
    m_quality->setCurrentIndex(comboIndexOf(m_shown3D.quality));
    m_quality->setToolTip(qualityTip);
    m_qualityLabel->setBuddy(m_quality);
    grid->addWidget(m_quality, gridRow, 1);
    ++gridRow;
    // Every choice, also of the level shown (Java's combo box fires its action every time).
    connect(
        m_quality, &QComboBox::activated, this,
        guarded([this](int index) { qualityChosen(index); }, QStringLiteral("renderQualityCombo")));

    // The three check boxes ("span 2, wrap").
    for (const Check check : {Check::RENDER_SHADOWS, Check::AMBIENT_OCCLUSION, Check::ROUGHNESS})
    {
        grid->addWidget(makeCheckBox(*m_renderingPanel, check), gridRow, 0, 1, 2);
        ++gridRow;
    }

    // setRenderingControlsEnabled(liveControlsAvailable), and without a live view the hint
    // ("span 2, gaptop 5").
    m_quality->setEnabled(m_live);
    if (!m_live)
    {
        m_renderingHint = makeLiveHint(*m_renderingPanel, QStringLiteral("renderingLiveHint"));
        grid->addWidget(m_renderingHint, gridRow, 0, 1, 2);
    }
}

void DisplaySettingsDialog::makeAdvancedPanel()
{
    // createAdvancedSettingsPanel(): JPanel(MigLayout("fillx, ins 10", "[grow]")), a check box a
    // row ("wrap"), at the top.
    auto* layout = makeChild<QVBoxLayout>(m_advancedPanel);
    layout->setContentsMargins(kTabInsets, kTabInsets, kTabInsets, kTabInsets);
    layout->setSpacing(kRelatedGap);
    for (const Check check :
         {Check::ORIGIN_AXES, Check::LIGHT_VISUALIZERS, Check::CAMERA_POINT_OF_INTEREST,
          Check::ROTATE_ROCKET_ON_DRAG, Check::SCALE_CARETS})
    {
        layout->addWidget(makeCheckBox(*m_advancedPanel, check));
    }
    // setAdvancedControlsEnabled(liveControlsAvailable), and without a live view the hint
    // ("gaptop 5").
    if (!m_live)
    {
        m_advancedHint = makeLiveHint(*m_advancedPanel, QStringLiteral("advancedLiveHint"));
        layout->addWidget(m_advancedHint);
    }
    layout->addStretch(1);
}

QCheckBox* DisplaySettingsDialog::makeCheckBox(QWidget& parent, Check check)
{
    const CheckTexts texts = checkTexts(check);
    auto*            box   = makeChild<QCheckBox>(&parent, texts.text);
    box->setObjectName(texts.name);
    box->setToolTip(texts.toolTip);
    box->setChecked(m_shown3D.checks.at(indexOf(check)));
    // setRenderingControlsEnabled(), setAdvancedControlsEnabled().
    box->setEnabled(m_live);
    m_checks.at(indexOf(check)) = box;
    // The check box's action listener: a click (the mouse, the space bar, click()), not a change
    // made by the dialog itself (Cancel's revert: Java's updatingRenderingControls).
    connect(box, &QCheckBox::clicked, this,
            guarded([this, check](bool checked) { checkClicked(check, checked); }, texts.name));
    return box;
}

const DisplaySettingsDialog::Row& DisplaySettingsDialog::row(DesignViewColors::Item item) const
{
    return m_rows.at(indexOf(item));
}

void DisplaySettingsDialog::updateResetButton(DesignViewColors::Item item)
{
    // updateResetButtonState(), with OpenRocket bug 91 fixed: enabled while the document has a
    // colour of its own, which the reset removes (Java: while the colour is not the theme's).
    row(item).reset->setEnabled(
        DesignViewColors::documentColor(documentPreferences(), item).has_value());
}

void DisplaySettingsDialog::updateView()
{
    // update2DView(), update3DView() and updateTextColors(): the panel's colours as the document's
    // preferences and the defaults give them (the 3D view's too), and its repaint.
    if (RocketPanel* const panel = m_panel.data(); panel != nullptr)
    {
        panel->updateBackgroundColors();
        panel->updateTextColors();
        apply3DColors(*panel, m_services.preferences());
    }
}

void DisplaySettingsDialog::saveAsDefaults()
{
    // Get current effective colors from buttons (which show the effective color); only save if
    // different from theme defaults.
    Preferences& preferences = m_services.preferences();
    for (const Item item : kColorItems)
    {
        const QColor           current = row(item).color->selectedColor();
        const std::string_view key     = DesignViewColors::applicationDefaultKey(item);
        if (!sameOpaqueColor(current, themeColorOf(item)))
        {
            preferences.putColor(key, ColorConversion::fromQColor(current));
        }
        else
        {
            preferences.putString(key, std::nullopt);
        }
    }
    // Figure3DPreferences.save(prefs, the values shown with the application's FXAA, MSAA and drag
    // sensitivity): all twelve keys.
    View3DPreferences::save(preferences, selected3DValues());
}

View3D* DisplaySettingsDialog::liveView() const
{
    // getScene3DOrchestrator(): rocketPanel.getFigure3d().getSceneController(), which exists from
    // the view's first frame on (the view live: View3D::isLive()) and stays after a return to 2D.
    const RocketPanel* const panel = m_panel.data();
    View3D* const            view  = panel != nullptr ? panel->view3D() : nullptr;
    if (view == nullptr || !view->isLive() || view->renderingConfiguration() == nullptr)
    {
        return nullptr;
    }
    return view;
}

void DisplaySettingsDialog::qualityChosen(int index)
{
    if (index < 0 || static_cast<std::size_t>(index) >= kRenderQualities.size())
    {
        return;
    }
    m_defaultStateClicks        = 0;
    const RenderQuality quality = kRenderQualities.at(static_cast<std::size_t>(index));
    // applyRenderingChange(config -> config.getQuality().setQuality(quality), true): the view
    // makes the scene's objects again at the new level (View3D::updateFigure()).
    applyLiveChange(
        [quality](RenderingConfiguration& config) { config.getQuality().setQuality(quality); });
}

void DisplaySettingsDialog::checkClicked(Check check, bool checked)
{
    m_defaultStateClicks = 0;
    // applyRenderingChange() of the box's three, applyVisualEffectsChange() of the Advanced tab's
    // five (whose origin axes and light visualizers the view's scene follows).
    applyLiveChange([check, checked](RenderingConfiguration& config) {
        setConfigValue(config, check, checked);
    });
}

void DisplaySettingsDialog::applyLiveChange(
    const std::function<void(RenderingConfiguration&)>& change)
{
    View3D* const view = liveView();
    if (view == nullptr)
    {
        return;
    }
    RenderingConfiguration& config = *view->renderingConfiguration();
    change(config);
    config.notifyListeners();
    // saveCurrent3DSettingsToDocument(): the nine values, each relative to the application's
    // default of now (putOrRemove).
    View3DPreferences::saveToDocument(documentPreferences(), m_services.preferences(),
                                      selected3DValues());
    // rocketPanel.getFigure3d().updateFigure(): a new level of detail rebuilds the scene.
    view->updateFigure();
}

void DisplaySettingsDialog::revertLiveSettings()
{
    // revert3DRenderingSettings() and revertAdvancedSettings(): the controls as they were shown
    // (without their listeners, Java's updatingRenderingControls), then the live view's
    // configuration; their write into the document (restoreDocument3DPreferences()) is the
    // caller's put-back of the stored values (OpenRocket bug 122).
    m_quality->setCurrentIndex(comboIndexOf(m_shown3D.quality));
    for (const Check check : kChecks)
    {
        checkBox(check).setChecked(m_shown3D.checks.at(indexOf(check)));
    }
    View3D* const view = liveView();
    if (view == nullptr)
    {
        return;
    }
    RenderingConfiguration& config = *view->renderingConfiguration();
    config.getQuality().setQuality(m_shown3D.quality);
    for (const Check check : kChecks)
    {
        setConfigValue(config, check, m_shown3D.checks.at(indexOf(check)));
    }
    config.notifyListeners();
    view->updateFigure();
}

DocumentPreferences& DisplaySettingsDialog::documentPreferences() const
{
    return m_document->getDocumentPreferences();
}

bool DisplaySettingsDialog::isOriginallySaved() const
{
    // The preview's writes change the colours and the 3D values alone, which Cancel puts back
    // (Java's test of the dialog writes a colour there itself); a change of any other preference
    // stays after a Cancel and keeps the design unsaved.
    return m_originallySaved && otherPreferencesOf(documentPreferences()) == m_otherPreferences;
}

void DisplaySettingsDialog::documentChanged(const DocumentChangeEvent& event)
{
    // A change of a component (a decal image's change is one of each component that shows it) or
    // of a simulation stays after a Cancel: OpenRocket's originalDocumentWasSaved ignored it, a
    // lost change (class comment). The document's preferences are compared when Cancel asks
    // (isOriginallySaved()); an event of the document itself changes nothing of the design (an
    // unused decal image removed) or comes with the components' events (undo, redo, a used decal
    // image removed).
    if (event.getComponent() != nullptr || event.getSimulation() != nullptr)
    {
        m_originallySaved = false;
    }
}

}  // namespace QtRocket::Gui

#pragma once

#include <array>
#include <cstddef>
#include <functional>
#include <optional>
#include <string_view>
#include <vector>

#include <QColor>
#include <QDialog>
#include <QObject>
#include <QPointer>

#include "QtRocket/document/events/DocumentChangeEvent.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/View3DPreferences.h"
#include "QtRocket/gui/figure/DesignViewColors.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/preferences/DocumentPreferences.h"
#include "QtRocket/simulation/customexpression/CustomExpression.h"
#include "QtRocket/util/Signal.h"

class QCheckBox;
class QComboBox;
class QGridLayout;
class QGroupBox;
class QLabel;
class QPushButton;
class QTabWidget;
class QWidget;

namespace QtRocket
{
class OpenRocketDocument;
class RenderingConfiguration;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class ColorChooserButton;
class RocketPanel;
class View3D;

/// The design view's display settings, the footer's "View settings" (OpenRocket's
/// DisplaySettingsDialog, swing gui/dialogs/): "Design View Display Settings", modal to the
/// application, over a RocketPanel and its document, which the design window opens when the panel
/// asks for it (RocketPanel::displaySettingsRequested(): showDialog(), Java's
/// RocketPanel.showDisplaySettingsDialog()).
///
/// Layout (MigLayout "fill, ins 15", "[grow]", "[grow][]"): a tab widget ("tabbedPane") with the
/// tabs "General" ("generalPanel", MigLayout "fill, ins 10", "[][grow][]") and "Advanced"
/// ("advancedPanel", MigLayout "fillx, ins 10", "[grow]"), then at the right the buttons "Save as
/// Default" ("saveAsDefaultButton", with its tooltip), "OK" ("okButton") and "Cancel"
/// ("cancelButton"), a paragraph gap apart.
///
/// The General tab has a row per colour of kColorItems (all of DesignViewColors' items, in its
/// order): "2D View Background:" ("label2D", the colour button "color2DButton", the reset button
/// "reset2DBgButton"), "2D View Text Color:" ("label2DText", "textColor2DButton",
/// "reset2DTextButton"), a paragraph gap ("wrap para"), "3D View Background:" ("label3D",
/// "color3DButton", "reset3DBgButton") and "3D View Text Color:" ("label3DText",
/// "textColor3DButton", "reset3DTextButton"), a paragraph gap; in each row the label and the colour
/// button share the row's tooltip, the colour button (a ColorChooserButton: "Select color" through
/// UserPrompts::askColor()) takes the row's width, and the reset button (Icons RESET, no text) has
/// the tooltip "Reset to factory default". Below the rows, as wide as the tab ("span 3, growx, wrap
/// para"), the box "3D Rendering" ("renderingPanel", MigLayout "fillx, ins 10", "[][grow]"):
/// "Level of detail:" ("renderQualityLabel", "gapright unrel") and its combo box
/// ("renderQualityCombo", "growx": "Low quality", "Normal quality", "High quality", RenderQuality's
/// values in order, GraphicsPreferencesPanel::renderQualityText()), sharing the tooltip "Choose the
/// 3D rendering quality and detail level.", then the check boxes "Render shadows"
/// ("renderShadowsCheckBox"), "Ambient occlusion" ("ambientOcclusionCheckBox") and "Surface
/// roughness" ("roughnessCheckBox"), each with its tooltip. The Advanced tab holds the check boxes
/// "Show origin axes" ("originAxesCheckBox"), "Show light visualizers"
/// ("lightVisualizersCheckBox"), "Show rotation pivot" ("cameraPointOfInterestCheckBox"), "Rotate
/// rocket when dragging" ("rotateRocketOnDragCheckBox") and "Scale carets with view"
/// ("scaleCaretsCheckBox"), each with its tooltip, at the top. (Checks, kChecks: the eight check
/// boxes in this order.)
///
/// Each colour button starts with the colour the design view shows (DesignViewColors::shownColor():
/// the document's, else the application's default, else the theme's). A change is live: it is
/// written into the document's preferences at once (DocumentPreferences::putColor(), "R,G,B": the
/// alpha of a translucent colour is not stored, and colours are compared without it), which marks
/// the design modified, and the design view shows it (RocketPanel::updateBackgroundColors(),
/// updateTextColors(); the panel follows its document's preferences too), which also hand the
/// window's 3D view the 3D colours (View3D::setCustomBackgroundColor(), setCustomTextColor(): the
/// document's, else the application's default, else none for the theme's), as Java's RocketPanel
/// does in the same two functions:
/// - a colour chosen is stored as the document's own unless it is the colour the design view
///   would show without one (colorWithoutDocumentColor(): the application's default when there is
///   one, else the theme's); that colour removes the document's own (OpenRocket bug 92);
/// - the reset button removes the document's own colour, and the colour button and the view then
///   show the colour without one (OpenRocket bug 91); it is enabled while the document has a
///   colour of its own.
///
/// The 3D settings (the box and the Advanced tab) are the window's 3D view's: live only while the
/// panel's 3D view is live when the dialog is made (isLive(): RocketPanel::view3D() exists, has a
/// surface, View3D::isLive(), and its scene, View3D::renderingConfiguration(); Java's
/// getSceneController() != null), which it stays after a return to 2D. Then they show the view's
/// configuration and a change sets it at once (the combo box's choice, also of the level shown,
/// and a click of a check box: View3D::renderingConfiguration()'s GraphicsQualitySettings or
/// VisualEffectsSettings, notifyListeners(), View3D::updateFigure(), which makes the scene's
/// objects again at a new level of detail) and writes all nine 3D values into the document's
/// preferences (View3DPreferences::saveToDocument() of selected3DValues(): each value removed when
/// it equals the application's default of the moment, stored otherwise), which marks the design
/// modified. Otherwise the controls show the document's values (View3DPreferences::
/// getRenderQuality() ... getCaretScaleWithView() of the document and the application), are
/// disabled, and the box and the tab each end with the label "Open a 3D view to adjust live
/// rendering settings." ("renderingLiveHint", "advancedLiveHint"; "gaptop 5").
///
/// "Save as Default" (handleSaveAsDefault()): while each colour button shows the colour a design
/// without colours of its own would show and the nine 3D values are the application's
/// (areSettingsAtDefault(): View3DPreferences::load() of the application's preferences), an
/// INFORMATION message "Already Using Defaults", "Your current settings are already at their
/// default values.", from the third click in a row on with the text "Your settings are already at
/// default. Are you testing if something will happen if you keep pressing this button? Well, it
/// worked!" (a change of a colour or of a 3D setting starts the count again); otherwise the
/// QUESTION "Save as Default", "Save the current display settings as default for all new
/// designs?" (UserPrompts::askYesNo()), and on yes each colour becomes the application's default
/// (the preference DesignView.default2D... or default3D..., "R,G,B"), or the default is removed
/// when the colour is the theme's, and the twelve 3D values are stored as the application's
/// (View3DPreferences::save() of selected3DValues(): the nine shown with the application's FXAA,
/// MSAA and drag sensitivity), then the INFORMATION "Settings Saved", "Display settings have been
/// saved as default for new designs.". The design view shows a new default colour once the dialog
/// has closed (showDialog()).
///
/// OK (Return, the default button: every button of the dialog is no auto-default) keeps the
/// changes. Cancel, Escape and the close button put the document's colours and 3D values back as
/// they were stored when the dialog was made (OpenRocket bug 122, below), the live 3D view's
/// configuration back to the values the dialog showed then, and the design view with them, and
/// mark the design saved again when it was saved then and nothing but the values it puts back
/// changed while the dialog was open (OpenRocketDocument::setSaved(): no document event tells of
/// it, so the window renews its title after the dialog: OpenRocket bug 93, WindowManager). The
/// preview's writes change the document's colours and 3D values alone, which Cancel puts back. A
/// change of a component or a simulation while the dialog is open (a decal image's file saved in
/// its editor, which the decal file watcher tells of during the dialog's event loop, changes the
/// components that show it; the design view's estimate adopts its run into a simulation), or of
/// another preference of the document (which Cancel does not put back), leaves the design unsaved
/// after a Cancel (isOriginallySaved()).
///
/// The document must outlive the dialog; the panel may go first (then nothing more is shown, and
/// a 3D change sets nothing).
///
/// Deviations from OpenRocket:
/// - OpenRocket bug 122: Java's Cancel writes the 3D values it found back through
///   Figure3DPreferences.saveToDocument(), which removes each one that equals this computer's
///   default, so a plain Cancel strips a design of its own 3D settings that happen to equal the
///   defaults (and marks it saved: the open design follows this computer's defaults from then on
///   without being marked modified, the next save, for any other change, writes the design
///   without them, and it renders otherwise where the defaults differ). QtRocket's Cancel puts
///   back the values stored when the dialog was made themselves (as for the colours below).
/// - OpenRocket bugs 91 and 92 (above): OpenRocket's reset showed the theme's colour until the
///   dialog closed, then the application's default, and was enabled while the colour differed
///   from the theme's; a colour chosen was stored unless it was the theme's, so the theme's own
///   colour could not be chosen over an application default.
/// - OpenRocket bug 93: after a Cancel that marked a saved design saved again, OpenRocket's title
///   kept its modified mark.
/// - A translucent colour is compared without its alpha, as it is stored (Java compares it with
///   its alpha, so a translucent copy of the theme's colour was stored as the theme's colour).
/// - The colour button takes a colour once its dialog is closed with OK (ColorChooserButton), and
///   the design view shows it then; Java's chooser shows and stores each colour picked at once.
/// - Not visible to users: Cancel puts back the stored values themselves (Java writes back the
///   colours it parsed, so a stored value that does not parse as a colour was removed, and one
///   written another way was rewritten).
/// - A change found while porting that OpenRocket loses: a change of a component or a simulation
///   of the design while the dialog is open (the decal editor's save of a decal image, through
///   the decal file watcher, which keeps polling during the dialog), or of a document preference
///   other than the values Cancel puts back, is not marked saved by Cancel. OpenRocket marked the
///   design saved whatever changed meanwhile, so that closing the window asked nothing and the
///   edited decal was lost (DisplaySettingsDialog.java:96, 170-171).
/// - Not visible to users: a 3D change sets the live configuration at once (QtRocket's view has
///   no render thread: Java queues the change as a task of its next frame), and a new level of
///   detail makes the scene's objects again only when it differs from the scene's (Java rebuilds
///   at every choice and at Cancel); "Show origin axes" and "Show light visualizers" set the
///   configuration alone, which the view's origin axes and light visualizers follow (Java's
///   dialog rebuilds them itself: RocketMeshBuilder.rebuildOriginAxes(),
///   setVisualizersVisible()).
/// - The live hints follow the related gap above them (Java: "gaptop 5").
/// - A 3D view whose surface failed after its scene was made (View3D's failure panel: its OpenGL
///   failed while rendering) is not live: the 3D settings are disabled, with the hints, though the
///   view keeps its scene and configuration (until a new surface takes it up again). Java's
///   liveness is getSceneController() != null (DisplaySettingsDialog.java:373, 474, 580-582),
///   which its canvas keeps after such a failure, so its controls stay enabled and set a scene
///   that is not drawn.
class DisplaySettingsDialog final : public QDialog
{
    Q_OBJECT

public:
    /// The eight 3D check boxes, in the dialog's order (CHECK_BOXES of the display-settings probe):
    /// the three of the "3D Rendering" box, then the five of the Advanced tab.
    enum class Check
    {
        RENDER_SHADOWS,            ///< "Render shadows" (shadowsEnabled).
        AMBIENT_OCCLUSION,         ///< "Ambient occlusion" (ambientOcclusionEnabled).
        ROUGHNESS,                 ///< "Surface roughness" (roughnessBumpEnabled).
        ORIGIN_AXES,               ///< "Show origin axes" (originAxesVisible).
        LIGHT_VISUALIZERS,         ///< "Show light visualizers" (lightVisualizersVisible).
        CAMERA_POINT_OF_INTEREST,  ///< "Show rotation pivot" (cameraPointOfInterestVisible).
        ROTATE_ROCKET_ON_DRAG,     ///< "Rotate rocket when dragging" (rotateRocketOnDrag).
        SCALE_CARETS,              ///< "Scale carets with view" (caretScaleWithView).
    };

    /// The gaps of the layouts, pixels: around the dialog ("ins 15"), around the tabs' contents
    /// and inside the "3D Rendering" box ("ins 10"), MigLayout's related gap (between the rows and
    /// the cells of a row), its unrelated gap (after a row's label: "gapright unrel") and its
    /// paragraph gap (between the buttons: "gap para"; between the rows' groups: "wrap para").
    static constexpr int kInsets       = 15;
    static constexpr int kTabInsets    = 10;
    static constexpr int kRelatedGap   = 6;
    static constexpr int kUnrelatedGap = 12;
    static constexpr int kParagraphGap = 12;
    /// From how many clicks in a row of "Save as Default" at the defaults on the other text shows
    /// (defaultStateClickCount >= 3).
    static constexpr int kFunnyClickCount = 3;
    /// The colours of DesignViewColors the General tab has a row for, in their order, which the
    /// dialog stores, compares, saves as defaults and puts back: all of them.
    static constexpr std::array kColorItems = DesignViewColors::kAllItems;
    /// The 3D check boxes in the dialog's order.
    static constexpr std::array kChecks{
        Check::RENDER_SHADOWS,        Check::AMBIENT_OCCLUSION, Check::ROUGHNESS,
        Check::ORIGIN_AXES,           Check::LIGHT_VISUALIZERS, Check::CAMERA_POINT_OF_INTEREST,
        Check::ROTATE_ROCKET_ON_DRAG, Check::SCALE_CARETS};
    /// The levels of detail in the combo box's order (GraphicsQualitySettings.RenderQuality.
    /// values()).
    static constexpr std::array kRenderQualities{RenderQuality::LOW, RenderQuality::MEDIUM,
                                                 RenderQuality::HIGH};
    /// The document's 3D keys the dialog writes and Cancel puts back, in Figure3DPreferences'
    /// order (DocumentPreferences::kPref3DRenderQuality ... kPref3DCaretScaleWithView).
    static constexpr std::array<std::string_view, 9> kDocument3DKeys{
        DocumentPreferences::kPref3DRenderQuality,
        DocumentPreferences::kPref3DShadowsEnabled,
        DocumentPreferences::kPref3DAmbientOcclusionEnabled,
        DocumentPreferences::kPref3DRoughnessBumpEnabled,
        DocumentPreferences::kPref3DOriginAxesVisible,
        DocumentPreferences::kPref3DLightVisualizersVisible,
        DocumentPreferences::kPref3DCameraPointOfInterestVisible,
        DocumentPreferences::kPref3DRotateRocketOnDrag,
        DocumentPreferences::kPref3DCaretScaleWithView};

    /// The dialog over @p panel and its document, not shown yet; @p services gives the questions
    /// and the preferences (the application's defaults). The values shown, whether the 3D
    /// settings are live, and the document's state are read now (what Cancel puts back).
    DisplaySettingsDialog(RocketPanel& panel, const GuiServices& services,
                          QWidget* parent = nullptr);
    ~DisplaySettingsDialog() override;
    DisplaySettingsDialog(const DisplaySettingsDialog&)            = delete;
    DisplaySettingsDialog& operator=(const DisplaySettingsDialog&) = delete;
    DisplaySettingsDialog(DisplaySettingsDialog&&)                 = delete;
    DisplaySettingsDialog& operator=(DisplaySettingsDialog&&)      = delete;

    /// RocketPanel.showDisplaySettingsDialog(): the dialog over @p panel, modal, parented to
    /// @p parent (the panel's window), made for the call (ModalDialog: a parent destroyed while it
    /// is open takes it along); once it has closed, the panel's colours again
    /// (RocketPanel::updateBackgroundColors(), updateTextColors(), and the 3D view's: a new
    /// application default) and its figures (updateFigures()), unless the panel went meanwhile.
    static void showDialog(QWidget* parent, RocketPanel& panel, const GuiServices& services);

    /// The tab widget ("tabbedPane").
    [[nodiscard]] QTabWidget& tabs() const noexcept { return *m_tabs; }
    /// The General tab ("generalPanel").
    [[nodiscard]] QWidget& generalPanel() const noexcept { return *m_generalPanel; }
    /// The Advanced tab ("advancedPanel").
    [[nodiscard]] QWidget& advancedPanel() const noexcept { return *m_advancedPanel; }
    /// The label of @p item's row.
    [[nodiscard]] QLabel& label(DesignViewColors::Item item) const;
    /// The colour button of @p item's row.
    [[nodiscard]] ColorChooserButton& colorButton(DesignViewColors::Item item) const;
    /// The reset button of @p item's row.
    [[nodiscard]] QPushButton& resetButton(DesignViewColors::Item item) const;
    /// The box "3D Rendering" ("renderingPanel").
    [[nodiscard]] QGroupBox& renderingPanel() const noexcept { return *m_renderingPanel; }
    /// "Level of detail:" ("renderQualityLabel").
    [[nodiscard]] QLabel& renderQualityLabel() const noexcept { return *m_qualityLabel; }
    /// The level of detail's combo box ("renderQualityCombo").
    [[nodiscard]] QComboBox& renderQualityCombo() const noexcept { return *m_quality; }
    /// The check box @p check.
    [[nodiscard]] QCheckBox& checkBox(Check check) const;
    /// The live hints of the box and of the Advanced tab ("renderingLiveHint",
    /// "advancedLiveHint"), null while the 3D settings are live.
    [[nodiscard]] QLabel* renderingLiveHint() const noexcept { return m_renderingHint; }
    [[nodiscard]] QLabel* advancedLiveHint() const noexcept { return m_advancedHint; }
    /// "Save as Default".
    [[nodiscard]] QPushButton& saveAsDefaultButton() const noexcept { return *m_saveAsDefault; }
    /// "OK".
    [[nodiscard]] QPushButton& okButton() const noexcept { return *m_ok; }
    /// "Cancel".
    [[nodiscard]] QPushButton& cancelButton() const noexcept { return *m_cancel; }

    /// Whether the 3D settings are live: the panel's 3D view was live when the dialog was made
    /// (the class comment; Java's liveControlsAvailable).
    [[nodiscard]] bool isLive() const noexcept { return m_live; }
    /// The level of detail the combo box shows (getSelectedRenderQuality()).
    [[nodiscard]] RenderQuality selectedRenderQuality() const;
    /// Whether the check box @p check is ticked.
    [[nodiscard]] bool isChecked(Check check) const;
    /// The twelve values a change writes into the document (nine of them) and "Save as Default"
    /// into the application's preferences: the level of detail and the eight check boxes shown,
    /// with the application's FXAA, MSAA and drag sensitivity (Figure3DPreferences.Values of
    /// saveCurrent3DSettingsToDocument() and saveAsDefaults()).
    [[nodiscard]] View3DPreferences::Values selected3DValues() const;

    /// The colour the design view shows for @p item while the document has none of its own: the
    /// application's default, else the theme's (DesignViewColors::applicationDefault(), else
    /// themeColor() of the application palette).
    [[nodiscard]] QColor colorWithoutDocumentColor(DesignViewColors::Item item) const;
    /// Whether every colour button shows the colour without a document colour (compared without
    /// the alpha) and the nine 3D values shown are the application's (areSettingsAtDefault()).
    [[nodiscard]] bool areSettingsAtDefault() const;
    /// How many clicks of "Save as Default" in a row found the settings at the defaults
    /// (defaultStateClickCount).
    [[nodiscard]] int defaultStateClickCount() const noexcept { return m_defaultStateClicks; }
    /// Whether Cancel marks the design saved again (originalDocumentWasSaved): the design was
    /// saved when the dialog was made, no component and no simulation of it changed since, and
    /// its preferences but the values the dialog puts back are as they were then (see the class
    /// comment).
    [[nodiscard]] bool isOriginallySaved() const;

    /// The colour @p color chosen for @p item (the colour button's colorChosen()): stored, the
    /// reset button and the view updated (see the class comment).
    void colorChosen(DesignViewColors::Item item, const QColor& color);
    /// The reset button of @p item (see the class comment).
    void resetColor(DesignViewColors::Item item);
    /// "Save as Default" (see the class comment).
    void handleSaveAsDefault();
    /// OK: keeps the changes and closes.
    void ok();
    /// Cancel: puts the colours, the 3D values, the live view's configuration and the saved state
    /// back and closes (once).
    void cancel();
    /// Escape and the close button: Cancel, a failure of it reported through Guard (context
    /// "cancelButton").
    void reject() override;

private:
    /// A colour's row of the General tab.
    struct Row
    {
        QLabel*             label = nullptr;
        ColorChooserButton* color = nullptr;
        QPushButton*        reset = nullptr;
    };
    /// What the 3D settings showed when the dialog was made, which Cancel puts back into the live
    /// view (originalRenderQuality ... originalCaretScaleWithView).
    struct Shown3D
    {
        RenderQuality                    quality{RenderQuality::HIGH};
        std::array<bool, kChecks.size()> checks{};
    };

    /// Makes @p item's row in the General tab's @p grid at @p gridRow.
    void makeRow(QGridLayout& grid, DesignViewColors::Item item, int gridRow);
    /// Makes the box "3D Rendering" (createRenderingSettingsPanel()).
    void makeRenderingPanel();
    /// Makes the Advanced tab's contents (createAdvancedSettingsPanel()).
    void makeAdvancedPanel();
    /// Makes the check box @p check of @p parent, showing the value of now.
    [[nodiscard]] QCheckBox* makeCheckBox(QWidget& parent, Check check);
    /// The row of @p item.
    [[nodiscard]] const Row& row(DesignViewColors::Item item) const;
    /// The reset button of @p item enabled while the document has a colour of its own
    /// (updateResetButtonState()).
    void updateResetButton(DesignViewColors::Item item);
    /// The design view's colours again (update2DView(), update3DView(), updateTextColors()).
    void updateView();
    /// saveAsDefaults(): each colour shown as the application's default, or none for the theme's,
    /// and the twelve 3D values.
    void saveAsDefaults();
    /// The window's 3D view while it is live, else null (getScene3DOrchestrator() != null).
    [[nodiscard]] View3D* liveView() const;
    /// A choice of the level of detail (the combo box's item @p index).
    void qualityChosen(int index);
    /// A click of the check box @p check, now @p checked.
    void checkClicked(Check check, bool checked);
    /// applyRenderingChange() and applyVisualEffectsChange(): @p change made to the live view's
    /// configuration, notifyListeners(), the nine 3D values written into the document
    /// (saveCurrent3DSettingsToDocument()), and the view's figure again; nothing without a live
    /// view.
    void applyLiveChange(const std::function<void(RenderingConfiguration&)>& change);
    /// revert3DRenderingSettings() and revertAdvancedSettings() without their write into the
    /// document (OpenRocket bug 122): the controls and the live view's configuration back to what
    /// the dialog showed when it was made.
    void revertLiveSettings();
    /// The document's preferences.
    [[nodiscard]] DocumentPreferences& documentPreferences() const;
    /// A change of the document while the dialog is open (@p event): a component's, a
    /// simulation's or one of its custom expressions (an event of the document itself) means the
    /// design is no longer what was saved, which Cancel then does not mark saved again.
    void documentChanged(const DocumentChangeEvent& event);

    /// The number of the document's keys Cancel puts back: the colours and the 3D values.
    static constexpr std::size_t kRestoredKeyCount = kColorItems.size() + kDocument3DKeys.size();

    GuiServices           m_services;
    OpenRocketDocument*   m_document;
    QPointer<RocketPanel> m_panel;
    /// Whether the document was saved when the dialog was made (originalDocumentWasSaved), and
    /// no component, no simulation and none of its custom expressions changed since.
    bool m_originallySaved;
    /// Whether the 3D settings are live (isLive()).
    bool m_live;
    /// The document's stored values of the colours (in the order of kColorItems) and of the 3D
    /// values (in the order of kDocument3DKeys) when the dialog was made (nullopt: none), which
    /// Cancel puts back.
    std::array<std::optional<DocumentPreferences::Value>, kRestoredKeyCount> m_originals;
    /// The 3D settings shown when the dialog was made.
    Shown3D m_shown3D;
    /// The document's other preferences (all but the keys of m_originals) when the dialog was
    /// made, which Cancel does not put back: a change of them keeps the design unsaved
    /// (isOriginallySaved()).
    DocumentPreferences::Map               m_otherPreferences;
    QTabWidget*                            m_tabs{nullptr};
    QWidget*                               m_generalPanel{nullptr};
    QWidget*                               m_advancedPanel{nullptr};
    std::array<Row, kColorItems.size()>    m_rows{};
    QGroupBox*                             m_renderingPanel{nullptr};
    QLabel*                                m_qualityLabel{nullptr};
    QComboBox*                             m_quality{nullptr};
    std::array<QCheckBox*, kChecks.size()> m_checks{};
    QLabel*                                m_renderingHint{nullptr};
    QLabel*                                m_advancedHint{nullptr};
    QPushButton*                           m_saveAsDefault{nullptr};
    QPushButton*                           m_ok{nullptr};
    QPushButton*                           m_cancel{nullptr};
    /// The easter egg's count (defaultStateClickCount).
    int m_defaultStateClicks{0};
    /// Whether Cancel ran (cancelling).
    bool m_cancelling{false};
    /// The document's custom expressions when the dialog was made (documentChanged()).
    std::vector<CustomExpression> m_customExpressions;
    /// The document's changes while the dialog lives (documentChanged()).
    Signal<const DocumentChangeEvent&>::ScopedConnection m_documentChanges;
};

}  // namespace QtRocket::Gui

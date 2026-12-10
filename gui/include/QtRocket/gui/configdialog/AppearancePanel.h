#pragma once

#include <array>
#include <memory>

#include <QMargins>
#include <QObject>
#include <QString>
#include <QWidget>

#include "QtRocket/gui/binding/AppearanceEditing.h"
#include "QtRocket/gui/binding/DoubleBinding.h"
#include "QtRocket/gui/binding/PropertySource.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/rocket/ComponentKind.h"

class QComboBox;
class QGroupBox;
class QGridLayout;
class QLabel;
class QPushButton;
class QTabWidget;
class QVBoxLayout;

namespace QtRocket
{
class OpenRocketDocument;
class UnitGroup;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class BindingScope;
class BoolBinding;
class BoolCheckBox;
class ColorBinding;
class ColorChooserButton;
class EnumComboBox;
class HexColorField;
class ObjectSelection;
class SliderMapping;
class TextureComboBox;
class UnitSelector;
class UnitSpinBox;
class ValueSlider;

/// The Appearance tab of the component configuration dialog (OpenRocket's AppearancePanel, swing
/// gui/configdialog/AppearancePanel.java): RocketComponentConfig adds it between Override and
/// Comment when the main component and every other selected component are massive (the 18 kinds
/// that are no rocket, stage, booster set or pod set; RocketComponentConfig.java:196-208).
///
/// "2D FIGURE STYLE" (AppearanceCfg.TitledBorder.2DFigureStyle; the components' 2D colour and line
/// style, which the design view draws), bound to the dialog's ComponentSelection:
/// - "Use default style" (RocketCompCfg.checkbox.Usedefaultcolor, objectName "colorDefault"),
///   ticked while the main component has no colour of its own. Ticking it gives every selected
///   component no colour and no line style (each then uses its class's defaults); unticking it
///   gives each its class's default colour (Preferences::getDefaultColor() along its
///   componentClassChain()) and default line style as QtRocket's figure takes it
///   (Preferences::getDefaultLineStyle(), RocketFigurePainter.h; Java's
///   UITheme.getDefaultLineStyle() ignores a saved default, C20 of the M5 scouting). While it is
///   ticked, the button, the colour, its text field and the line style are disabled (Java:
///   fDefault's enable components).
/// - "Save as default style" (RocketCompCfg.but.Saveasdefstyle, "saveAsDefault"): the main
///   component's colour, if it has one, becomes its class's default colour (the preferences' node
///   componentColors, "R,G,B" under the class's simple name, Preferences::setDefaultColor()) and
///   every selected component loses its colour; then the same for the line style (componentStyle,
///   setDefaultLineStyle()). Disabled while "Use default style" is ticked.
/// - "Component color:" (RocketCompCfg.lbl.Componentcolor): the colour button
///   ("figureColorButton", ColorChooserButton) shows the main component's colour or its class's
///   default; the user's choice (ColorChooserButton::colorChosen()) sets it on every selected
///   component (ColorBinding over componentColorSource()). Its HexColorField
///   ("figureColorHexField") shows the main component's colour, nothing for none when the tab
///   opens, and after every change of the rocket its colour or the default (Java's two listeners,
///   AppearancePanel.java:285-313).
/// - "Component line style:" (RocketCompCfg.lbl.Complinestyle): an EnumComboBox ("LineStyle") of
///   "Default style" (LineStyle.Defaultstyle: no line style of its own) and the four styles.
///
/// "3D APPEARANCE" (AppearanceCfg.TitledBorder.3DAppearance; the paint, texture and decal of the 3D
/// view, saved in the design, which the design view's "3D Finished" draws), over the tab's
/// AppearanceEditing model (made over the dialog's selection, kept by the panel; its fields bound
/// through an ObjectSelection of it kept in the dialog's BindingScope):
/// - When every selected component is an InsideColorComponent (AppearanceEditing::hasInside()),
///   first "Use separate appearance for outside and inside" ("customInside"; for a fin set main
///   component "... for left and right side(s)", with its tooltip), and "Appearance for edges:"
///   ("edgesText") with its two-item combo box ("edgesComboBox": Outside, Inside, or Left Side,
///   Right Side; index 1 is the inside), both enabled while separate; a choice of an edges item
///   gives it to every selected component, the item shown too (Java's action listener). While
///   separate, the sections
///   are the tabs ("outsideInsidePane") Outside and Inside (Left Side, Right Side), whose tooltips
///   are Java's literals "Outside Tool Tip" and "Inside Tool Tip"; otherwise the outside section
///   alone. When the box changes, the dialog takes the size of its contents (Java: parent.pack()).
/// - Each section ("outsidePanel", "insidePanel"; Java: appearanceSection()): "Use default
///   appearance" (AppearanceCfg.lbl.Usedefault, "materialDefault"); "Texture:" with the
///   TextureComboBox ("textureDropDown") and its buttons "Select file" ("chooseTextureBtn",
///   DecalFileActions::selectFile()), Edit ("editBtn", the decal editor), Create texture
///   ("createTextureBtn") and Delete ("deleteTextureBtn", DecalFileActions::deleteTexture());
///   "Color:" with the paint's ColorChooserButton ("colorButton") and HexColorField
///   ("colorHexField"); "Scale:" x ("ScaleX") and y ("ScaleY") and "Offset:" x ("OffsetU") and y
///   ("OffsetV") in TextureUnit; "Shine:" ("Shine") and "Opacity:" ("Opacity"), each a spin box, a
///   unit selector and a slider from 0 to 1 in percent; "Rotation:" ("Rotation") with its unit
///   selector and a slider from -pi to pi; "Opacity affects texture" ("OpacityAffectsTexture");
///   "Repeat:" ("EdgeMode"). Every field but the box is disabled while the box is ticked.
///   - Edit is enabled while the section has a texture image and does not use the default (Java);
///     Create texture, for the kinds Java's TextureCreationService supports
///     (isTextureCreationSupported()), while the section does not use the default, and otherwise
///     disabled with the tooltip AppearanceCfg.but.createTexture.ttip.unsupported. Edit runs the
///     decal editor (util/DecalEditor, Java's editButtonAction(): EditDecalHelper.editDecal() of
///     the main component and the section's image, with the decal editor preference of
///     settings/DecalEditorPreferences and the copy of "just this one" bounded as Select file's,
///     ComponentLimits; then the image it gives set on the section, AppearanceEditing::
///     setImage(), which reaches every selected component). Create texture makes a texture for
///     the main component (Java's handleCreateTexture(): DecalFileActions::createTexture(), the
///     dialog, the texture of util/TextureCreationService, its file registered and chosen on the
///     section), resets the section's texture transforms when its dialog says so
///     (AppearanceEditing::resetTextureTransforms()), then runs Edit's decal editor on it.
///   - Delete, as Java's: enabled while the section does not use the default whenever the box
///     changes (and when the tab opens), else as the texture combo box's selection changes,
///     enabled while a texture image is selected; so Delete may be enabled with "<none>" selected,
///     and then says so (kept as Java, plan 12.4).
///
/// NOTHING IS WRITTEN when the tab opens (the open-design exits' Cancel checks). Every write goes
/// into the dialog's undo session ("Modify <Name>"), whose Cancel undoes it.
///
/// The panel keeps no component pointer: the bindings reach the components through the selection
/// and the model by id. release() ends the model (the dialog that closes: RocketComponentConfig::
/// release()), and so every binding over it; the destructor does too.
///
/// Deviations from OpenRocket:
/// - OpenRocket bug 56, fixed: Java's colour button writes the colour its own refresh shows (its
///   property change listener, also fired by setSelectedColor()), so "Use default style" leaves an
///   explicit copy of the default colour; here only the user's choice writes
///   (ColorChooserButton::colorChosen()).
/// - OpenRocket bug 57, fixed: Java's line style list shows its "Default style" row blank, and
///   choosing it does nothing (EnumModel's null); here it reads "Default style" and gives the
///   components no line style of their own (EnumBinding's null item).
/// - OpenRocket bug 58, fixed: a hex field writes nothing while its text is unchanged and keeps the
///   colour's alpha (HexColorField).
/// - OpenRocket bug 61, fixed: Java's "Use default style" and "Use default appearance" boxes keep
///   their own state, set when the tab opens (BooleanModel(c.getColor() == null)), so after "Save
///   as default style" the box stays unticked while the component has no colour, and an edit made
///   elsewhere is not shown; here each box shows the main component's state (no colour, no
///   appearance of the side) whenever it changes.
/// - Unticking "Use default style" in a multi-component edit gives each selected component its own
///   class's default colour and line style (the user's decision U3); Java's setColor() forwards the
///   main component's default to every other component.
/// - The Rotation unit selector is disabled with the section's other fields while it uses the
///   default; Java leaves it enabled (its UnitSelector is not among the box's enable components,
///   AppearancePanel.java:828).
/// - The texture section's file actions and multi-component writes are AppearanceEditing's,
///   DecalListModel's, DecalFileActions' and TextureCreationService's (their deviations).
/// Kept as Java: the hex field of the 2D colour is empty, for a component without a colour, until
/// the rocket first changes; a texture scale of 0 (an infinite scale); Delete enabled with no
/// texture selected.
///
/// GUI thread only.
class AppearancePanel final : public QWidget
{
    Q_OBJECT

public:
    using Side = AppearanceEditing::Side;

    /// The widgets of one section (Java: appearanceSection()).
    struct Section
    {
        /// The section's page ("outsidePanel", "insidePanel").
        QWidget*            panel          = nullptr;
        BoolCheckBox*       useDefault     = nullptr;
        TextureComboBox*    texture        = nullptr;
        QPushButton*        selectFile     = nullptr;
        QPushButton*        edit           = nullptr;
        QPushButton*        createTexture  = nullptr;
        QPushButton*        deleteTexture  = nullptr;
        ColorChooserButton* paint          = nullptr;
        HexColorField*      paintHex       = nullptr;
        UnitSpinBox*        scaleX         = nullptr;
        UnitSpinBox*        scaleY         = nullptr;
        UnitSpinBox*        shine          = nullptr;
        UnitSelector*       shineUnit      = nullptr;
        ValueSlider*        shineSlider    = nullptr;
        UnitSpinBox*        offsetU        = nullptr;
        UnitSpinBox*        offsetV        = nullptr;
        UnitSpinBox*        opacity        = nullptr;
        UnitSelector*       opacityUnit    = nullptr;
        ValueSlider*        opacitySlider  = nullptr;
        UnitSpinBox*        rotation       = nullptr;
        UnitSelector*       rotationUnit   = nullptr;
        ValueSlider*        rotationSlider = nullptr;
        BoolCheckBox*       opacityAffects = nullptr;
        EnumComboBox*       edgeMode       = nullptr;
        /// The labels in Java's order: "Texture:", "Color:", "Scale:", "x:", "y:", "Shine:",
        /// "Offset:", "x:", "y:", "Opacity:", "Rotation:", "Repeat:".
        std::array<QLabel*, 12> labels{};
    };

    /// The Appearance tab of the components of @p scope's selection, components of @p document's
    /// rocket, whose bindings @p scope keeps; @p services gives the preferences, the questions and
    /// the application's directory and decal bounds. Reads, writes nothing.
    /// @throws BugError when the scope's selection is null or invalid
    AppearancePanel(OpenRocketDocument& document, const GuiServices& services, BindingScope& scope,
                    QWidget* parent);
    ~AppearancePanel() override;
    AppearancePanel(const AppearancePanel&)            = delete;
    AppearancePanel& operator=(const AppearancePanel&) = delete;
    AppearancePanel(AppearancePanel&&)                 = delete;
    AppearancePanel& operator=(AppearancePanel&&)      = delete;

    /// The tab's model; invalid once release() ended it.
    [[nodiscard]] AppearanceEditing& editing() const noexcept { return *m_editing; }
    /// The ObjectSelection of the model the 3D fields are bound over.
    [[nodiscard]] const std::shared_ptr<ObjectSelection>& editingSelection() const noexcept
    {
        return m_editingSelection;
    }

    // ------------------------------------------------------------------ 2D Figure Style

    [[nodiscard]] QGroupBox&    figureStyleGroup() const noexcept { return *m_figureStyle; }
    [[nodiscard]] BoolCheckBox& useDefaultStyleBox() const noexcept { return *m_colorDefault; }
    [[nodiscard]] QPushButton&  saveAsDefaultButton() const noexcept { return *m_saveAsDefault; }
    [[nodiscard]] ColorChooserButton& figureColorButton() const noexcept { return *m_figureColor; }
    [[nodiscard]] HexColorField&      figureColorHexField() const noexcept { return *m_figureHex; }
    [[nodiscard]] EnumComboBox&       lineStyleComboBox() const noexcept { return *m_lineStyle; }
    /// "Component color:" and "Component line style:".
    [[nodiscard]] QLabel& figureColorLabel() const noexcept { return *m_figureColorLabel; }
    [[nodiscard]] QLabel& lineStyleLabel() const noexcept { return *m_lineStyleLabel; }

    // ------------------------------------------------------------------ 3D Appearance

    [[nodiscard]] QGroupBox& appearanceGroup() const noexcept { return *m_appearance; }

    /// Whether the panel has the section @p side (Side::INSIDE only with hasInside()).
    [[nodiscard]] bool hasSection(Side side) const noexcept;
    /// The section @p side.
    /// @throws BugError when there is none (hasSection())
    [[nodiscard]] const Section& section(Side side) const;

    /// "Use separate appearance ...", "Appearance for edges:" and its combo box, and the sections'
    /// tabs; null without an inside section.
    [[nodiscard]] BoolCheckBox* separateBox() const noexcept { return m_customInside; }
    [[nodiscard]] QLabel*       edgesLabel() const noexcept { return m_edgesText; }
    [[nodiscard]] QComboBox*    edgesComboBox() const noexcept { return m_edgesCombo; }
    [[nodiscard]] QTabWidget*   sideTabs() const noexcept { return m_sideTabs; }
    /// Whether the sections show as the tabs (the inside and outside are separate).
    [[nodiscard]] bool showsSideTabs() const noexcept { return m_tabsShown; }

    /// Commits the pending edits of the hex fields (HexColorField::commit()); true when one wrote.
    bool commitAll();

    /// Ends the model, and every binding over it (see the class comment). Nothing when it has
    /// ended already.
    void release() noexcept;

    /// Whether Create texture can make a texture for a main component of @p kind
    /// (TextureCreationService::isComponentSupported(): the fin sets, the nose cone, the
    /// transition, the body tube, the inner tube and the tube coupler).
    [[nodiscard]] static bool isTextureCreationSupported(ComponentKind kind) noexcept;

private:
    void addFigureStyle(QVBoxLayout& layout);
    void addFigureColor(QGridLayout& grid);
    /// "Save as default style" (see the class comment).
    void saveAsDefaultStyle();
    void addAppearance(QVBoxLayout& layout);
    void addInsideFlags(QGridLayout& grid);
    /// Makes the section @p side as a child of @p parent.
    void makeSection(Side side, QWidget& parent);
    void addTextureRow(Side side, Section& section, QGridLayout& grid);
    void addPaintRow(Side side, Section& section, QGridLayout& grid);
    void addNumberRows(Side side, Section& section, QGridLayout& grid);
    /// A binding of the 3D number @p source in @p units, kept in the scope.
    [[nodiscard]] std::shared_ptr<DoubleBinding> number(DoubleSource source, const UnitGroup& units,
                                                        const DoubleBinding::Options& options);
    /// A spin box, a unit selector and a slider of @p binding under @p mapping, named @p property,
    /// in a row of their own (a child of @p parent).
    [[nodiscard]] static QWidget* sliderRow(QWidget&                              parent,
                                            const std::shared_ptr<DoubleBinding>& binding,
                                            const QString& property, const SliderMapping& mapping,
                                            UnitSpinBox*& spin, UnitSelector*& unit,
                                            ValueSlider*& slider);
    void                          connectSection(Side side, Section& section);
    static void                   orderSectionFocus(const Section& section);

    /// Shows the 2D colour (the button and the text) after a change of the rocket.
    void refreshFigureColor();
    /// The button Edit of @p side, enabled while it has an image and does not use the default.
    void refreshEditButton(Side side);
    /// The user's choice of the edges' item @p index (0 the outside, 1 the inside), written to
    /// every selected component, the item shown too (Java's action listener).
    void edgesChosen(int index);
    /// The edges' combo box from its binding.
    void refreshEdges();
    /// Shows the sections as the tabs or the outside section alone, as the inside and outside are
    /// separate or not; @p pack: the dialog then takes the size of its contents.
    void arrangeSections(bool pack);
    /// Fits the dialog to its contents (Java: parent.pack()).
    void packDialog();
    /// The title of the tab of @p side: "Outside" and "Inside", or a fin set's "Left Side" and
    /// "Right Side".
    [[nodiscard]] QString sideTitle(Side side) const;

    /// Select file, Edit (the decal editor, util/DecalEditor), Create texture and Delete of
    /// @p side.
    void selectFile(Side side);
    void editDecal(Side side);
    void createTexture(Side side);
    void deleteTexture(Side side);

    [[nodiscard]] Section& sectionOf(Side side);
    /// The default colour of the main component's class (Preferences::getDefaultColor()).
    [[nodiscard]] Color defaultFigureColor() const;

    OpenRocketDocument*                m_document;
    GuiServices                        m_services;
    BindingScope*                      m_scope;
    ComponentKind                      m_mainKind;
    std::unique_ptr<AppearanceEditing> m_editing;
    std::shared_ptr<ObjectSelection>   m_editingSelection;

    QVBoxLayout*                  m_layout{nullptr};
    QGroupBox*                    m_figureStyle{nullptr};
    BoolCheckBox*                 m_colorDefault{nullptr};
    QPushButton*                  m_saveAsDefault{nullptr};
    QLabel*                       m_figureColorLabel{nullptr};
    ColorChooserButton*           m_figureColor{nullptr};
    HexColorField*                m_figureHex{nullptr};
    QLabel*                       m_lineStyleLabel{nullptr};
    EnumComboBox*                 m_lineStyle{nullptr};
    std::shared_ptr<ColorBinding> m_figureColorBinding;

    QGroupBox*                   m_appearance{nullptr};
    QGridLayout*                 m_appearanceGrid{nullptr};
    BoolCheckBox*                m_customInside{nullptr};
    QLabel*                      m_edgesText{nullptr};
    QComboBox*                   m_edgesCombo{nullptr};
    std::shared_ptr<BoolBinding> m_edgesBinding;
    QTabWidget*                  m_sideTabs{nullptr};
    bool                         m_tabsShown{false};
    bool                         m_arranged{false};
    /// The margins of a section that is a tab's page (its layout's own).
    QMargins                                     m_pageMargins;
    std::array<Section, 2>                       m_sections{};
    std::array<bool, 2>                          m_hasSection{};
    std::array<std::shared_ptr<ColorBinding>, 2> m_paintBindings{};
};

}  // namespace QtRocket::Gui

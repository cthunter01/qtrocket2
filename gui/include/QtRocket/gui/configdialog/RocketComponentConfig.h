#pragma once

#include <memory>
#include <optional>

#include <QObject>
#include <QPointer>
#include <QString>
#include <QWidget>

#include "QtRocket/gui/binding/PropertySource.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/widgets/BindingScope.h"
#include "QtRocket/rocket/ComponentKind.h"

class QGridLayout;
class QHBoxLayout;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QTabWidget;
class QVBoxLayout;

namespace QtRocket
{
class OpenRocketDocument;
class Preferences;
class RocketComponent;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class AppearancePanel;
class ComponentSelection;
class DescriptionArea;
class IconToggleButton;
class KebabMenu;
class PresetComboBox;
class StyledLabel;
class TextCommitter;

/// The contents of the component configuration dialog (OpenRocket's RocketComponentConfig, swing
/// gui/configdialog/RocketComponentConfig.java): the configuration of the selected components,
/// with the parts every component kind shares. The panel of a kind (BodyTubeConfig, ...)
/// derives from it and inserts its own tabs in front (insertTab(), as Java's tabbedPane.insertTab(
/// ..., 0)); several components of different classes get this class itself (ConfigPanelFactory).
///
/// - The header: "Component name:" and the name field, which commits on Enter and on the loss of
///   the focus and then commits the comment too (a TextCommitter of both: Java's
///   TextFieldListener); a name given to several components names them all. Then, when every
///   selected component is of the main component's class and that class takes presets (Java:
///   allSameType && getPresetType() != null, the 13 kinds of presetTypeOf()), the preset row: the
///   preset combo box (PresetComboBox on a PresetBinding of the selection: "Custom" and the
///   favourite presets; Java's "growx 110" against the name field's "growx", here the stretch
///   factors 110 and 100) and the button "Parts Library" (PresetModel.lbl.partsLib), which opens
///   the parts library (selectPreset()). The focus goes from the name field to the combo box and
///   the button, then to the tabs (Java's order list). Last, the header menu (KebabMenu,
///   objectName "kebabMenu"; Java: addHeaderActionMenu(), RocketComponentConfig.java:225-260)
///   when the panel's dialog belongs to a window that has header actions
///   (ConfigDialogHeaderActions::of() of the dialog's parent, the window it was shown for; Java:
///   the dialog's owner is a BasicFrame) and there is one to show: the actions in their order, the
///   window's (Milestone 5: Scale..., which main/ConfigDialogRequests is to install for every
///   design window with the menu items of plan 12.7's run 3; until then no window has any). A
///   panel that is not in a dialog, or whose window has none, has no menu.
/// - The tabs: the panel's own, then "Override" (the mass, the CG and the CD), "Appearance"
///   (AppearancePanel; RocketCompCfg.tab.Appearance, "Component's appearance") when the main
///   component and every other selected component are massive (isAllMassive(): no rocket, stage,
///   booster set or pod set), and "Comment".
/// - Below them the component's description (DescriptionArea, ComponentInfo.<class>), hidden until
///   the info button shows it; not in a multi-component edit.
/// - The button row: the info button, the bold "Multi-component edit" label of a multi-component
///   edit (its tooltip names the components), the mass label "Component mass: <m>" with
///   "(overridden to <m>)" or "(overridden by <name>)" (only when every selected component is
///   massive and only one is selected; the preset "<manufacturer> <part>" in front of it), the
///   buttons a panel adds (addButton()), Cancel and OK. The dialog (ComponentConfigDialog) connects
///   Cancel and OK.
///
/// The Override tab: for the mass, the CG and the CD a check box, "Override for all subcomponents"
/// (enabled while the check box is on), a bold label "Mass overridden by <name>" when an ancestor
/// overrides it (the whole block disabled then, decided when the panel is made, as Java), and the
/// number field (mass: at least 0, slider 0, 30 g, 1 kg; CG: at least 0, slider from 0 to the
/// extent of the component and its children, computed when the panel is made, or to the
/// component's length; CD: any value, no unit selector, slider -1 to 1). The CD shows, while it is
/// not overridden, the CD the force analysis gives at the preferences' default Mach number
/// (ComponentDrag::getOverrideCD(); cached per event of the rocket by the binding, it is a whole
/// analysis), or the Error's text in its place; switching the override on stores that CD in every
/// selected component (each its own, all calculated before the first is switched: an override
/// changes the calculated CD of other components) before it switches it on (Java's
/// getOverrideCD() stores the calculated CD whenever it is read).
///
/// The bindings live in scope() (Java: register() and invalidateMe()); a subclass makes its own
/// there too, and the shared panels (PlacementPanel, MaterialPanel, the AppearancePanel, ...) take
/// the scope; release() and commitAll() reach the Appearance tab's model and hex fields too. The
/// panel
/// keeps no component pointer: it reaches the components through the selection, which drops them
/// in the TREE or UNDO change that ends it. updateFields() refreshes what no binding shows (the
/// mass label); the dialog calls it after every other change of the rocket (Java's updateFields()).
///
/// The presets (Java: selectPreset(), PresetModel.setSelectedItem() and setFocusElement()):
/// - selectPreset() opens the parts library one turn of the event loop later (Java: invokeLater),
///   through UserPrompts::choosePreset(), with the panel as its parent, for the main component:
///   its kind, and the diameters and the flipped nose cone of
///   PresetDiameterFilters::forComponent(). Nothing happens when the panel has no preset row or its
///   selection has ended meanwhile (the dialog closed). When the parts library is left, the combo
///   box reads the favourites again (PresetBinding::reread(): they may have been ticked in it),
///   and a preset chosen there is applied as the combo box applies one
///   (PresetComboBox::choosePreset(): the undo position "Use Preset <name>", then loadPreset() on
///   every selected component), also when it is the main component's preset already (Java's
///   setSelectedItem()).
/// - Once a preset is chosen, there or in the combo box (PresetComboBox::presetChosen()), the
///   field the panel names (setPresetFocusField(); Java: focusElement) takes the focus one turn of
///   the event loop later (Java: setFocusElement() with invokeLater), when it is visible and
///   enabled (Java's requestFocusInWindow() gives no focus to a field that is not showing). The
///   panels name their length field: BodyTubeConfig, LaunchLugConfig, InnerTubeConfig,
///   TubeFinSetConfig, and RingComponentConfig for a ThicknessRingComponent (a tube coupler, an
///   engine block); the other kinds that take presets name none, as in Java.
/// - While a component is based on a preset its fields look and work as always (Java).
///
/// Deviations from OpenRocket:
/// - The header menu holds the window's header actions alone: Java's "Export as OBJ" is not in
///   QtRocket and its "Export as SVG" comes with Milestone 8, so Milestone 5's menu holds Scale...
///   without the separator Java puts after it.
/// - Component names never change the markup of a text: they are escaped in the multi-component
///   tooltip and in the CD's "overridden by" label (rich text), and the mass and CG "overridden by"
///   labels and the mass label are plain text (Java inserts the names into HTML, or into a label
///   that takes a text starting with <html> as HTML).
/// - Switching the CD override on gives every selected component its own calculated CD, all of
///   them calculated before the first is switched. Java's override starts from the CD each
///   component stored when it was last read: the main component's as the dialog showed it, the
///   others' from whenever something last read them.
/// As Java: the CG slider's maximum is computed from the main component, its maxL starting at
/// Double.MIN_VALUE (the smallest positive double); updateFields() hides the description again.
class RocketComponentConfig : public QWidget
{
    Q_OBJECT

public:
    /// The configuration of the components of @p selection, a selection of the rocket of
    /// @p document; @p services gives the preferences (the default Mach number, the default
    /// units) and the application's materials.
    /// @throws BugError when @p selection is null or invalid
    RocketComponentConfig(OpenRocketDocument& document, const GuiServices& services,
                          std::shared_ptr<ComponentSelection> selection, QWidget* parent);
    ~RocketComponentConfig() override;
    RocketComponentConfig(const RocketComponentConfig&)            = delete;
    RocketComponentConfig& operator=(const RocketComponentConfig&) = delete;
    RocketComponentConfig(RocketComponentConfig&&)                 = delete;
    RocketComponentConfig& operator=(RocketComponentConfig&&)      = delete;

    [[nodiscard]] OpenRocketDocument& document() const noexcept { return *m_document; }
    [[nodiscard]] const GuiServices&  services() const noexcept { return m_services; }
    [[nodiscard]] const std::shared_ptr<ComponentSelection>& selection() const noexcept
    {
        return m_scope.selection();
    }
    /// The bindings of the panel and of its shared panels.
    [[nodiscard]] BindingScope& scope() noexcept { return m_scope; }

    /// Whether the panel edits a component just added (Java: setNewComponent()); the dialog's
    /// Cancel then asks to undo adding it.
    void setNewComponent(bool newComponent) noexcept { m_newComponent = newComponent; }
    [[nodiscard]] bool isNewComponent() const noexcept { return m_newComponent; }

    /// Whether every selected component is of the main component's class.
    [[nodiscard]] bool isAllSameType() const noexcept { return m_allSameType; }
    /// Whether every selected component is massive.
    [[nodiscard]] bool isAllMassive() const noexcept { return m_allMassive; }
    /// The kind of the main component when the panel was made.
    [[nodiscard]] ComponentKind mainKind() const noexcept { return m_mainKind; }

    // ---------------------------------------------------------------------------- the tabs

    [[nodiscard]] QTabWidget& tabs() const noexcept { return *m_tabs; }

    /// Inserts @p page as the tab @p index titled @p title with the tooltip @p toolTip (Java:
    /// tabbedPane.insertTab()).
    void insertTab(int index, QWidget& page, const QString& title, const QString& toolTip);

    /// The title of the selected tab (Java: getSelectedTabName()); empty without tabs.
    [[nodiscard]] QString selectedTabName() const;
    [[nodiscard]] int     selectedTabIndex() const;
    /// Selects the tab titled @p title, the first one when there is none (Java: setSelectedTab()).
    void setSelectedTab(const QString& title);
    void setSelectedTabIndex(int index);

    // ---------------------------------------------------------------------------- the rows

    [[nodiscard]] QLineEdit&      nameField() const noexcept { return *m_nameField; }
    [[nodiscard]] QPlainTextEdit& commentArea() const noexcept { return *m_commentArea; }
    [[nodiscard]] TextCommitter&  textCommitter() const noexcept { return *m_textCommitter; }
    /// The info button and the component's description; null for a multi-component edit and for
    /// a kind without a description.
    [[nodiscard]] IconToggleButton* componentInfoButton() const noexcept { return m_infoButton; }
    [[nodiscard]] DescriptionArea*  componentInfo() const noexcept { return m_componentInfo; }
    [[nodiscard]] StyledLabel&      multiComponentEditLabel() const noexcept
    {
        return *m_multiCompEditLabel;
    }
    [[nodiscard]] StyledLabel& infoLabel() const noexcept { return *m_infoLabel; }
    [[nodiscard]] QPushButton& okButton() const noexcept { return *m_okButton; }
    /// The Appearance tab; null when a selected component is not massive.
    [[nodiscard]] AppearancePanel* appearancePanel() const noexcept { return m_appearancePanel; }
    /// The header menu; null without one (see the class comment).
    [[nodiscard]] KebabMenu*   headerMenu() const noexcept { return m_headerMenu; }
    [[nodiscard]] QPushButton& cancelButton() const noexcept { return *m_cancelButton; }

    /// Adds @p button to the button row, before Cancel (Java: addButtons(JButton...)).
    void addButton(QPushButton& button);

    // ---------------------------------------------------------------------------- the presets

    /// The preset combo box (objectName "presetComboBox", Java's field) and the "Parts Library"
    /// button ("selectPresetButton") of the header; null when the panel has no preset row (see
    /// the class comment).
    [[nodiscard]] PresetComboBox* presetComboBox() const noexcept { return m_presetCombo; }
    [[nodiscard]] QPushButton*    partsLibraryButton() const noexcept { return m_partsLibrary; }

    /// The field that takes the focus once a preset is chosen (Java: focusElement); null for
    /// none.
    [[nodiscard]] QWidget* presetFocusField() const noexcept { return m_presetFocusField.data(); }

    /// Opens the parts library for the main component one turn of the event loop later (Java:
    /// selectPreset(), see the class comment): the "Parts Library" button, and the dialog for a
    /// new component (ComponentConfigDialog's auto-open).
    void selectPreset();

    /// Refreshes what no binding shows: the mass label (Java: updateFields(); a subclass that
    /// overrides it calls this one).
    virtual void updateFields();

    /// Commits the pending edits of every field (BindingScope::commitAll()); a panel with edits of
    /// its own that no binding holds commits them too (FreeformFinSetConfig: the point table's
    /// open cell editor) and calls this one.
    virtual bool commitAll();

    /// Ends the bindings before the dialog goes (BindingScope::release()).
    void release() noexcept;

    /// Puts Cancel and OK last in the focus chain, after the fields the panel and its subclass
    /// made (Java: the "order" list with Cancel and OK at its end).
    void orderFocus();

    /// The description of @p kind (ComponentInfo.<class>), HTML without <html>.
    [[nodiscard]] static QString componentInfoText(ComponentKind kind);

    /// The source of the override CD as the Override tab shows it (see the class comment):
    /// ComponentDrag::getOverrideCD() at @p preferences' default Mach number, read at every read.
    [[nodiscard]] static DoubleSource overrideCDSource(const Preferences& preferences);
    /// The source of "Override coefficient of drag" of the components of @p selection: switching
    /// it on stores each component's calculated CD first, all of them calculated before any of
    /// them is switched (see the class comment).
    [[nodiscard]] static BoolSource cdOverriddenSource(
        const Preferences& preferences, const std::shared_ptr<ComponentSelection>& selection);

    /// The maximum of the CG override's slider when it is a constant (Java, overrideTab()): the
    /// extent of @p component and its subtree, or a childless fin set's bounding box; nullopt when
    /// the slider ends at the component's length.
    [[nodiscard]] static std::optional<double> overrideCGExtent(const RocketComponent& component);

protected:
    /// Names @p field, a field of the panel, as the one that takes the focus once a preset is
    /// chosen (Java: focusElement = spin).
    void setPresetFocusField(QWidget& field);

private:
    void addHeader();
    void addPresetRow(QWidget& header, QHBoxLayout& layout);
    /// The header menu, when the window has header actions (see the class comment).
    void addHeaderActionMenu(QWidget& header, QHBoxLayout& layout);
    /// The parts library itself (selectPreset()'s queued call).
    void openPartsLibrary();
    /// Gives the focus to presetFocusField() (presetChosen()'s queued call).
    void focusPresetField();
    void addOverrideTab();
    void addMassOverride(QGridLayout& grid);
    void addCGOverride(QGridLayout& grid);
    void addCDOverride(QGridLayout& grid);
    void addAppearanceTab();
    void addCommentTab();
    void addButtonRow();
    void addComponentInfo(QHBoxLayout& buttons);

    OpenRocketDocument* m_document;
    GuiServices         m_services;
    BindingScope        m_scope;
    ComponentKind       m_mainKind{ComponentKind::ROCKET};
    bool                m_allSameType{true};
    bool                m_allMassive{false};
    bool                m_newComponent{false};

    QVBoxLayout*      m_layout{nullptr};
    QLineEdit*        m_nameField{nullptr};
    QPlainTextEdit*   m_commentArea{nullptr};
    TextCommitter*    m_textCommitter{nullptr};
    QTabWidget*       m_tabs{nullptr};
    DescriptionArea*  m_componentInfo{nullptr};
    IconToggleButton* m_infoButton{nullptr};
    StyledLabel*      m_multiCompEditLabel{nullptr};
    StyledLabel*      m_infoLabel{nullptr};
    QHBoxLayout*      m_buttonRow{nullptr};
    QPushButton*      m_cancelButton{nullptr};
    QPushButton*      m_okButton{nullptr};
    PresetComboBox*   m_presetCombo{nullptr};
    QPushButton*      m_partsLibrary{nullptr};
    KebabMenu*        m_headerMenu{nullptr};
    AppearancePanel*  m_appearancePanel{nullptr};
    QPointer<QWidget> m_presetFocusField;
};

}  // namespace QtRocket::Gui

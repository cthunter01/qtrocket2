#pragma once

#include "QtRocket/gui/binding/MaterialBinding.h"
#include "QtRocket/gui/util/UserPrompts.h"

namespace QtRocket
{
class OpenRocketDocument;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class GuiServices;
class MaterialComboBox;

/// What the buttons of a material combo box's popup do (OpenRocket: the action listeners of
/// MaterialComboBox.createComboBox(), swing gui/widgets/MaterialComboBox.java, and
/// MaterialModel.addCustomMaterial(), gui/adaptors/MaterialModel.java:94-115), for the
/// configuration panels that make the combo boxes (MaterialPanel, and the combo boxes of
/// ParachuteConfig, StreamerConfig and FinSetConfig's fillets):
/// - "Add custom material" (MaterialComboBox::addCustomMaterialRequested()): the custom material
///   dialog (UserPrompts::askCustomMaterial(), modal) over the combo box's window (Java:
///   SwingUtilities.getWindowAncestor(parentUIComponent), the configuration dialog) with
///   customMaterialRequest(); after its OK the combo box (a QPointer) and its binding
///   (MaterialBinding::isValid()) are checked again, as the dialog's event loop may have closed
///   the configuration dialog or ended the binding's selection (a TREE or UNDO change), and then
///   the binding adds the material of the answer's fields (MaterialBinding::addCustomMaterial():
///   findMaterial() in the application's materials, the application's or the design's database
///   as "Add material to application database" says, set on every selected component).
/// - "Edit materials" (MaterialComboBox::editMaterialsRequested()): the preferences dialog on its
///   Materials tab over the window of the design (GuiServices::preferencesOpener():
///   PreferencesOpener::showPreferences(document, PreferencesTab::MATERIALS); Java:
///   PreferencesDialog.showPreferences(frame, TAB_MATERIALS) for the frame whose design view shows
///   the combo box's document); nothing when the services have no opener.
/// The combo box emits both requests after its popup has closed (a zero-time QTimer), so that the
/// modal dialogs never run inside the popup's event. Each request runs through Guard, the combo
/// box's object name as the context.
///
/// Deviations from OpenRocket (not visible in normal use):
/// - Nothing is asked once the binding's selection is invalid (its components were replaced or
///   removed, or its dialog went), and the dialog's answer is dropped when the combo box was
///   destroyed or the selection ended while the dialog was open. Java sets the new material on
///   the components it holds, whatever became of them.
/// - "Edit materials" does nothing once the binding's selection is invalid: the design may have
///   gone with its rocket (Java opens the preferences of the frame of the document, if any).
namespace MaterialComboActions
{

/// The request of the custom material dialog of a combo box over @p binding (Java's
/// MaterialModel.addCustomMaterial(): CustomMaterialDialog(window, getSelectedItem(), true, false,
/// true, "Define custom material")): the title "Define custom material"
/// (MaterialModel.title.Defcustmat), no note, the binding's value as the material whose type alone
/// the dialog takes (copyTypeOnly: an empty name, a density and a shear modulus of 0, the group
/// Custom), and "Add material to application database" unticked.
[[nodiscard]] UserPrompts::CustomMaterialRequest customMaterialRequest(
    const MaterialBinding& binding);

/// The fields MaterialBinding::addCustomMaterial() takes from the dialog's @p answer: its name (in
/// UTF-8), density, shear modulus, group and "Add material to application database" (the type is
/// the binding's).
[[nodiscard]] MaterialBinding::CustomMaterialFields customMaterialFields(
    const UserPrompts::CustomMaterialAnswer& answer);

/// Connects the requests of @p combo to addCustomMaterial() and editMaterials() with @p services
/// (copied: a copy refers to the same services) and @p document, the design of @p combo's binding:
/// the connections end with @p combo. The document is used only while the binding's selection is
/// valid (it lives as long as its rocket, whose end makes the selection invalid).
void connectComboBox(MaterialComboBox& combo, const GuiServices& services,
                     const OpenRocketDocument& document);

/// "Add custom material" of @p combo (see the namespace comment): asks @p services' prompts, then
/// adds the material through the combo box's binding, which tells the combo box. Nothing once the
/// binding's selection is invalid; the answer is dropped when @p combo is destroyed or the
/// selection ended while the dialog was open.
/// @throws BugError when the answer's type is not the binding's or its name is blank (the
///         dialog answers neither)
void addCustomMaterial(MaterialComboBox& combo, const GuiServices& services);

/// "Edit materials" of @p combo: the preferences dialog on its Materials tab over the window of
/// @p document (PreferencesOpener::showPreferences()). Nothing without an opener or once the
/// binding's selection is invalid.
void editMaterials(const MaterialComboBox& combo, const GuiServices& services,
                   const OpenRocketDocument& document);

}  // namespace MaterialComboActions

}  // namespace QtRocket::Gui

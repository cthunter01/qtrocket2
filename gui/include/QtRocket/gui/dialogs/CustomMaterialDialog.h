#pragma once

#include <memory>
#include <optional>

#include <QDialog>
#include <QObject>
#include <QString>

#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/BindingScope.h"
#include "QtRocket/material/Material.h"

class QCheckBox;
class QComboBox;
class QDialogButtonBox;
class QGridLayout;
class QLabel;
class QLineEdit;
class QPushButton;
class QWidget;

namespace QtRocket::Gui
{

class DoubleBinding;
class StyledLabel;
class UnitSelector;
class UnitSpinBox;

/// OpenRocket's CustomMaterialDialog (swing gui/dialogs/CustomMaterialDialog.java): "Custom
/// material", which the material combo boxes' "Add custom material" (MaterialModel
/// .addCustomMaterial()) and the Materials page's New and Edit (MaterialEditPanel) open through
/// UserPrompts::askCustomMaterial(). Application-modal, from the top:
/// - the request's title, bold and followed by ':' ("headingLabel": Java's JLabel
///   "<html><b>" + title + ":", indented by MigLayout's paragraph gap, "gapleft para"), when it
///   has one, a paragraph gap lower when there is no note; then the request's note one point
///   smaller ("noteLabel", StyledLabel(note, -1)), when it has one, a paragraph gap above the
///   fields;
/// - "Material name:" and the name field ("nameField", fifteen columns wide at least:
///   JTextField(15)): the material's name, empty without a material or when only its type is taken
///   (UserPrompts::CustomMaterialRequest::copyTypeOnly, Java's onlyCopyTypeFromMaterial);
/// - "Material type:" and, without a material, a combo box of Bulk, Surface and Line ("typeBox",
///   Bulk chosen; Java removes Custom from Material.Type.values()), or with one a label of its type
///   ("typeValueLabel");
/// - "Material density:", its spin box ("densitySpinner") and unit selector ("densityUnit"): a
///   value of its own in the type's density unit group (kg/m^3, kg/m^2 or kg/m; shown in the
///   group's default unit), at least 0; the material's density, or 0 without a material or with
///   copyTypeOnly;
/// - "In-Plane Shear Modulus (G):", its spin box ("shearModulusSpinner") and unit selector
///   ("shearModulusUnit"): a value of its own in Pa (the shear modulus unit group, shown in its
///   default unit, GPa), at least 0; the material's, or 0 as the density; shown for every type, as
///   in Java (whose comment says "only for BULK materials");
/// - "Material group:" and the combo box of the 13 groups in MaterialGroup.ALL_GROUPS' order
///   ("groupBox"): the material's group, or Custom as the density;
/// - "Add material to application database" ("addBox"), ticked as the request says, when the
///   request has the box (Java's saveOption; every caller of Java has it);
/// - OK ("okButton", the default button) and Cancel ("closeButton", Java's local), in the
///   platform's order (Java: MigLayout's "tag ok" and "tag cancel").
/// The grid's rows are MigLayout's unrelated gap apart and its columns the related gap
/// ("gap rel unrel").
///
/// A choice in the type combo box (Java's action listener: updateDensityModel() and
/// updateShearModulusModel()) starts the density and the shear modulus again at 0, the density in
/// the new type's unit group, each in its group's default unit: also when the type chosen is the
/// one shown (a JComboBox fires its action then too) and when the type changes otherwise.
///
/// OK commits a pending edit of either spin box (a button that takes no focus, as on macOS,
/// leaves it pending) and closes the dialog; answer() is then the dialog's fields
/// (UserPrompts::CustomMaterialAnswer: Java's getMaterial() reads them, trimming the name as
/// String.trim() does), of which the caller makes the material (Databases.findMaterial(), O-M5-9).
/// Cancel, Escape and the window's close button close it without an answer
/// (GUIUtil.setDisposableDialogOptions(): Escape closes the dialog).
///
/// The dialog holds no material, component or database: a parent destroyed while it is open takes
/// it along, and the question then answers nothing (ask()).
///
/// Deviations from OpenRocket:
/// - OpenRocket bug 78: OK is disabled while the trimmed name is empty, so that no nameless
///   material can be made (Java accepts it, and a design saved with it reopens with the
///   component's default material and a warning, "Illegal material specification, ignoring.").
/// - OpenRocket bug 79: the shear modulus's least value is 0, as the density's; Java passes the
///   index of the unit GPa (1) where DoubleModel takes the minimum, so that 0 becomes 1 Pa, a
///   material then unequal to its twin with no shear modulus, shown as "0 GPa" by the Materials
///   page.
/// - The dialog answers its fields (UserPrompts) and the caller makes and adds the material, where
///   Java's getMaterial() looks it up in the application's materials itself.
class CustomMaterialDialog final : public QDialog
{
    Q_OBJECT

public:
    /// MigLayout's paragraph gap ("gapleft para", "wrap para").
    static constexpr int kParagraphGap = 12;
    /// MigLayout's related gap, between the grid's columns ("gap rel unrel").
    static constexpr int kRelatedGap = 6;
    /// MigLayout's unrelated gap, between the grid's rows ("gap rel unrel").
    static constexpr int kUnrelatedGap = 12;
    /// The name field's least width in columns (JTextField(15)).
    static constexpr int kNameColumns = 15;
    /// How much smaller the note is (StyledLabel(note, -1)).
    static constexpr double kNoteSize = -1.0;

    /// The dialog of @p request, not shown yet.
    /// @throws BugError when the request's material is of the type CUSTOM (no database holds
    ///         one: Java's getMaterial() would fail)
    explicit CustomMaterialDialog(const UserPrompts::CustomMaterialRequest& request,
                                  QWidget*                                  parent = nullptr);
    ~CustomMaterialDialog() override;
    CustomMaterialDialog(const CustomMaterialDialog&)            = delete;
    CustomMaterialDialog& operator=(const CustomMaterialDialog&) = delete;
    CustomMaterialDialog(CustomMaterialDialog&&)                 = delete;
    CustomMaterialDialog& operator=(CustomMaterialDialog&&)      = delete;

    /// Asks @p request, modal, parented to @p parent (or none): the fields when OK closed it,
    /// nullopt for Cancel, Escape, the close button and a parent destroyed while it is open (the
    /// dialog is made for the call: ModalDialog), and for a dialog accepted otherwise with an
    /// empty name (none of its own buttons can).
    /// @throws BugError as the constructor
    [[nodiscard]] static std::optional<UserPrompts::CustomMaterialAnswer> ask(
        QWidget* parent, const UserPrompts::CustomMaterialRequest& request);

    /// The fields as OK answers them: the type (the request material's, else the combo box's),
    /// the name trimmed as String.trim() trims it (possibly empty here), the density and the
    /// shear modulus in SI units, the group, and whether "Add material to application database"
    /// is ticked (false without the box).
    [[nodiscard]] UserPrompts::CustomMaterialAnswer answer() const;

    /// The type the fields are of: the request material's, else the type combo box's.
    [[nodiscard]] Material::Type materialType() const;

    /// The name field's text trimmed as String.trim() trims it (CustomMaterialDialog.getMaterial():
    /// the characters at or below U+0020 at both ends).
    [[nodiscard]] QString trimmedName() const;

    /// The widgets, in the order of the dialog. Those the request leaves out are null: the
    /// heading without a title, the note without a note, the type combo box with a material and
    /// the type's label without one, the check box without the request's addToDatabase.
    [[nodiscard]] QLabel*       headingLabel() const noexcept { return m_heading; }
    [[nodiscard]] StyledLabel*  noteLabel() const noexcept { return m_note; }
    [[nodiscard]] QLineEdit&    nameField() const noexcept { return *m_nameField; }
    [[nodiscard]] QComboBox*    typeBox() const noexcept { return m_typeBox; }
    [[nodiscard]] QLabel*       typeValueLabel() const noexcept { return m_typeValueLabel; }
    [[nodiscard]] UnitSpinBox&  densitySpinner() const noexcept { return *m_densitySpinner; }
    [[nodiscard]] UnitSelector& densityUnit() const noexcept { return *m_densityUnit; }
    [[nodiscard]] UnitSpinBox&  shearModulusSpinner() const noexcept
    {
        return *m_shearModulusSpinner;
    }
    [[nodiscard]] UnitSelector& shearModulusUnit() const noexcept { return *m_shearModulusUnit; }
    [[nodiscard]] QComboBox&    groupBox() const noexcept { return *m_groupBox; }
    [[nodiscard]] QCheckBox*    addBox() const noexcept { return m_addBox; }
    [[nodiscard]] QPushButton&  okButton() const noexcept { return *m_ok; }
    [[nodiscard]] QPushButton&  cancelButton() const noexcept { return *m_cancel; }

    /// The values of the density and the shear modulus fields (Java's density and shearModulus
    /// models): new ones after each choice in the type combo box.
    [[nodiscard]] const std::shared_ptr<DoubleBinding>& densityBinding() const noexcept
    {
        return m_density;
    }
    [[nodiscard]] const std::shared_ptr<DoubleBinding>& shearModulusBinding() const noexcept
    {
        return m_shearModulus;
    }

    /// OK: commits the spin boxes' pending edits and closes the dialog with QDialog::Accepted;
    /// nothing while the trimmed name is empty (OpenRocket bug 78).
    void ok();

private:
    /// Adds the rows of the fields to @p grid, the layout of @p fields.
    void addFields(QWidget& fields, QGridLayout& grid,
                   const UserPrompts::CustomMaterialRequest& request);
    /// The type combo box's action (updateDensityModel(), updateShearModulusModel()): the density
    /// and the shear modulus at 0 again, the density in the chosen type's unit group.
    void typeChosen();
    /// New values of the density and the shear modulus, shown by their spin boxes and unit
    /// selectors.
    void setValues(Material::Type type, double density, double shearModulus);
    /// OK is enabled while the trimmed name is not empty (OpenRocket bug 78).
    void updateOkEnabled();

    BindingScope                   m_bindings;
    std::optional<Material::Type>  m_materialType;
    std::shared_ptr<DoubleBinding> m_density;
    std::shared_ptr<DoubleBinding> m_shearModulus;
    QLabel*                        m_heading{nullptr};
    StyledLabel*                   m_note{nullptr};
    QLineEdit*                     m_nameField{nullptr};
    QComboBox*                     m_typeBox{nullptr};
    QLabel*                        m_typeValueLabel{nullptr};
    UnitSpinBox*                   m_densitySpinner{nullptr};
    UnitSelector*                  m_densityUnit{nullptr};
    UnitSpinBox*                   m_shearModulusSpinner{nullptr};
    UnitSelector*                  m_shearModulusUnit{nullptr};
    QComboBox*                     m_groupBox{nullptr};
    QCheckBox*                     m_addBox{nullptr};
    QDialogButtonBox*              m_buttons{nullptr};
    QPushButton*                   m_ok{nullptr};
    QPushButton*                   m_cancel{nullptr};
};

}  // namespace QtRocket::Gui

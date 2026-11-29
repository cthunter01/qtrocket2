#include "QtRocket/gui/dialogs/CustomMaterialDialog.h"

#include <array>
#include <memory>
#include <optional>
#include <string>

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFontMetrics>
#include <QGridLayout>
#include <QLabel>
#include <QLatin1Char>
#include <QLineEdit>
#include <QPushButton>
#include <QString>
#include <QVBoxLayout>
#include <QVariant>
#include <QWidget>
#include <Qt>

#include "QtRocket/gui/binding/DoubleBinding.h"
#include "QtRocket/gui/dialogs/ModalDialog.h"
#include "QtRocket/gui/util/EnumText.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/StyledLabel.h"
#include "QtRocket/gui/widgets/UnitSelector.h"
#include "QtRocket/gui/widgets/UnitSpinBox.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/material/MaterialGroup.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Strings.h"

namespace QtRocket::Gui
{

namespace
{

/// The types the type combo box offers: Material.Type.values() without CUSTOM, in their order.
constexpr std::array<Material::Type, 3> kOfferedTypes{Material::Type::BULK, Material::Type::SURFACE,
                                                      Material::Type::LINE};

/// The grid's columns: the labels, the spin boxes (and the fields spanning to the end), the unit
/// selectors, and the empty panel that takes the rest ("growx").
constexpr int kLabelColumn   = 0;
constexpr int kFieldColumn   = 1;
constexpr int kUnitColumn    = 2;
constexpr int kStretchColumn = 3;
/// The columns a field spanning to the end takes ("span, growx").
constexpr int kFieldSpan = 3;

/// The context of the dialog's guarded slots.
[[nodiscard]] QString context()
{
    return QStringLiteral("Custom material");
}

/// The type of a material the dialog can edit.
/// @throws BugError for CUSTOM
[[nodiscard]] std::optional<Material::Type> requestType(
    const UserPrompts::CustomMaterialRequest& request)
{
    if (!request.material.has_value())
    {
        return std::nullopt;
    }
    const Material::Type type = request.material->getType();
    if (type == Material::Type::CUSTOM)
    {
        bug("The custom material dialog edits a bulk, surface or line material, not a CUSTOM one");
    }
    return type;
}

/// The request's material when it gives the fields their values (Java: !onlyCopyTypeFromMaterial
/// && material != null), else null.
[[nodiscard]] const Material* valuesSource(
    const UserPrompts::CustomMaterialRequest& request) noexcept
{
    if (!request.material.has_value() || request.copyTypeOnly)
    {
        return nullptr;
    }
    return &*request.material;
}

/// Adds the number row of @p spinner and @p unit at @p row of @p grid, after @p label.
void addNumberRow(QGridLayout& grid, int row, QLabel* label, UnitSpinBox* spinner,
                  UnitSelector* unit)
{
    grid.addWidget(label, row, kLabelColumn);
    grid.addWidget(spinner, row, kFieldColumn);
    grid.addWidget(unit, row, kUnitColumn);
    label->setBuddy(spinner);
}

}  // namespace

CustomMaterialDialog::CustomMaterialDialog(const UserPrompts::CustomMaterialRequest& request,
                                           QWidget*                                  parent)
  : QDialog(parent), m_bindings(*this, nullptr), m_materialType(requestType(request))
{
    setObjectName(QStringLiteral("CustomMaterialDialog"));
    //: custmatdlg.title.Custommaterial
    setWindowTitle(tr("Custom material"));
    // Dialog.ModalityType.APPLICATION_MODAL.
    setWindowModality(Qt::ApplicationModal);
    auto* layout = makeChild<QVBoxLayout>(this);

    // The title: "gapleft para, span, wrap" and " para" without a note; the note: "span, wrap
    // para".
    if (!request.title.isEmpty())
    {
        m_heading =
            makeChild<QLabel>(this, QStringLiteral("<html><b>") + request.title + QLatin1Char(':'));
        m_heading->setObjectName(QStringLiteral("headingLabel"));
        m_heading->setTextFormat(Qt::RichText);
        m_heading->setContentsMargins(kParagraphGap, 0, 0, 0);
        layout->addWidget(m_heading);
        if (request.note.isEmpty())
        {
            layout->addSpacing(kParagraphGap);
        }
    }
    if (!request.note.isEmpty())
    {
        m_note = makeChild<StyledLabel>(this, request.note, kNoteSize);
        m_note->setObjectName(QStringLiteral("noteLabel"));
        layout->addWidget(m_note);
        layout->addSpacing(kParagraphGap);
    }

    // MigLayout("fill, gap rel unrel").
    auto* fields = makeChild<QWidget>(this);
    fields->setObjectName(QStringLiteral("fields"));
    auto* grid = makeChild<QGridLayout>(fields);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setHorizontalSpacing(kRelatedGap);
    grid->setVerticalSpacing(kUnrelatedGap);
    addFields(*fields, *grid, request);
    layout->addWidget(fields);

    // "tag ok" and "tag cancel": the platform's order of the two.
    m_buttons = makeChild<QDialogButtonBox>(this);
    m_buttons->setObjectName(QStringLiteral("buttons"));
    //: dlg.but.ok
    m_ok = m_buttons->addButton(tr("OK"), QDialogButtonBox::AcceptRole);
    m_ok->setObjectName(QStringLiteral("okButton"));
    //: dlg.but.cancel
    m_cancel = m_buttons->addButton(tr("Cancel"), QDialogButtonBox::RejectRole);
    m_cancel->setObjectName(QStringLiteral("closeButton"));
    // GUIUtil.setDisposableDialogOptions(this, okButton): OK is the default button (also before
    // the dialog is shown, when the button box would make it so).
    m_ok->setDefault(true);
    layout->addWidget(m_buttons);

    connect(m_ok, &QPushButton::clicked, this, guarded([this] { ok(); }, context()));
    connect(m_cancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_nameField, &QLineEdit::textChanged, this,
            guarded([this] { updateOkEnabled(); }, context()));
    updateOkEnabled();
    // pack().
    adjustSize();
}

CustomMaterialDialog::~CustomMaterialDialog()
{
    // Before ~QDialog hides the dialog, whose focus loss can still commit a spin box's edit.
    m_bindings.release();
}

void CustomMaterialDialog::addFields(QWidget& fields, QGridLayout& grid,
                                     const UserPrompts::CustomMaterialRequest& request)
{
    const Material* const copied = valuesSource(request);
    int                   row    = 0;

    // "Material name:" and JTextField(15) ("span, growx, wrap").
    //: custmatdlg.lbl.Materialname
    auto* nameLabel = makeChild<QLabel>(&fields, tr("Material name:"));
    nameLabel->setObjectName(QStringLiteral("nameLabel"));
    grid.addWidget(nameLabel, row, kLabelColumn);
    m_nameField = makeChild<QLineEdit>(
        &fields, copied != nullptr ? QtStrings::fromUtf8(copied->getName()) : QString());
    m_nameField->setObjectName(QStringLiteral("nameField"));
    m_nameField->setMinimumWidth(m_nameField->fontMetrics().averageCharWidth() * kNameColumns);
    grid.addWidget(m_nameField, row, kFieldColumn, 1, kFieldSpan);
    nameLabel->setBuddy(m_nameField);
    ++row;

    // "Material type:" and the combo box of the types without a material, its type's name with
    // one ("span, growx, wrap").
    //: custmatdlg.lbl.Materialtype
    auto* typeLabel = makeChild<QLabel>(&fields, tr("Material type:"));
    typeLabel->setObjectName(QStringLiteral("typeLabel"));
    grid.addWidget(typeLabel, row, kLabelColumn);
    if (m_materialType.has_value())
    {
        m_typeValueLabel = makeChild<QLabel>(&fields, enumText(*m_materialType));
        m_typeValueLabel->setObjectName(QStringLiteral("typeValueLabel"));
        grid.addWidget(m_typeValueLabel, row, kFieldColumn, 1, kFieldSpan);
    }
    else
    {
        m_typeBox = makeChild<QComboBox>(&fields);
        m_typeBox->setObjectName(QStringLiteral("typeBox"));
        for (const Material::Type type : kOfferedTypes)
        {
            m_typeBox->addItem(enumText(type), QVariant::fromValue(static_cast<int>(type)));
        }
        // typeBox.setSelectedItem(Material.Type.BULK).
        m_typeBox->setCurrentIndex(0);
        grid.addWidget(m_typeBox, row, kFieldColumn, 1, kFieldSpan);
        typeLabel->setBuddy(m_typeBox);
    }
    ++row;

    // The density and the shear modulus (updateDensityModel(), updateShearModulusModel()): the
    // spin boxes "w 70lp", the unit selectors "w 30lp", then an empty panel ("growx, wrap").
    const Material::Type type = materialType();
    m_density = m_bindings.make<DoubleBinding>(copied != nullptr ? copied->getDensity() : 0.0,
                                               unitGroup(unitGroupId(type)), 0.0);
    // OpenRocket bug 79: the least value is 0 (Java's DoubleModel gets the index of GPa, 1, as
    // its minimum: 1 Pa).
    m_shearModulus =
        m_bindings.make<DoubleBinding>(copied != nullptr ? copied->getInPlaneShearModulus() : 0.0,
                                       unitGroup(UnitGroupId::SHEAR_MODULUS), 0.0);
    //: custmatdlg.lbl.Materialdensity
    auto* densityLabel = makeChild<QLabel>(&fields, tr("Material density:"));
    densityLabel->setObjectName(QStringLiteral("densityLabel"));
    m_densitySpinner = makeChild<UnitSpinBox>(&fields, m_density);
    m_densitySpinner->setObjectName(QStringLiteral("densitySpinner"));
    m_densityUnit = makeChild<UnitSelector>(&fields, m_density);
    m_densityUnit->setObjectName(QStringLiteral("densityUnit"));
    addNumberRow(grid, row, densityLabel, m_densitySpinner, m_densityUnit);
    ++row;

    //: custmatdlg.lbl.ShearModulus
    auto* shearLabel = makeChild<QLabel>(&fields, tr("In-Plane Shear Modulus (G):"));
    shearLabel->setObjectName(QStringLiteral("shearModulusLabel"));
    m_shearModulusSpinner = makeChild<UnitSpinBox>(&fields, m_shearModulus);
    m_shearModulusSpinner->setObjectName(QStringLiteral("shearModulusSpinner"));
    m_shearModulusUnit = makeChild<UnitSelector>(&fields, m_shearModulus);
    m_shearModulusUnit->setObjectName(QStringLiteral("shearModulusUnit"));
    addNumberRow(grid, row, shearLabel, m_shearModulusSpinner, m_shearModulusUnit);
    ++row;

    // "Material group:" and the combo box of MaterialGroup.ALL_GROUPS ("span, growx, wrap").
    //: custmatdlg.lbl.MaterialGroup
    auto* groupLabel = makeChild<QLabel>(&fields, tr("Material group:"));
    groupLabel->setObjectName(QStringLiteral("groupLabel"));
    grid.addWidget(groupLabel, row, kLabelColumn);
    m_groupBox = makeChild<QComboBox>(&fields);
    m_groupBox->setObjectName(QStringLiteral("groupBox"));
    for (const MaterialGroup group : kAllMaterialGroups)
    {
        m_groupBox->addItem(enumText(group), QVariant::fromValue(static_cast<int>(group)));
    }
    const MaterialGroup chosen = copied != nullptr ? copied->getGroup() : MaterialGroup::CUSTOM;
    m_groupBox->setCurrentIndex(m_groupBox->findData(static_cast<int>(chosen)));
    grid.addWidget(m_groupBox, row, kFieldColumn, 1, kFieldSpan);
    groupLabel->setBuddy(m_groupBox);
    ++row;

    // The save option ("span, wrap").
    if (request.addToDatabase.has_value())
    {
        //: custmatdlg.checkbox.Addmaterial
        m_addBox = makeChild<QCheckBox>(&fields, tr("Add material to application database"));
        m_addBox->setObjectName(QStringLiteral("addBox"));
        m_addBox->setChecked(*request.addToDatabase);
        grid.addWidget(m_addBox, row, kLabelColumn, 1, kFieldSpan + 1);
    }
    grid.setColumnStretch(kStretchColumn, 1);

    if (m_typeBox != nullptr)
    {
        // Java's action listener, which a JComboBox fires on every choice (also of the item
        // chosen): activated(). A change made otherwise starts the fields again too, so that they
        // are always in the chosen type's unit group.
        connect(m_typeBox, &QComboBox::activated, this,
                guarded([this] { typeChosen(); }, context()));
        connect(m_typeBox, &QComboBox::currentIndexChanged, this,
                guarded([this] { typeChosen(); }, context()));
    }
}

std::optional<UserPrompts::CustomMaterialAnswer> CustomMaterialDialog::ask(
    QWidget* parent, const UserPrompts::CustomMaterialRequest& request)
{
    ModalDialog<CustomMaterialDialog> dialog(parent, request);
    const int                         result   = dialog.exec();
    const CustomMaterialDialog* const answered = dialog.get();
    if (result != QDialog::Accepted || answered == nullptr)
    {
        return std::nullopt;
    }
    UserPrompts::CustomMaterialAnswer answer = answered->answer();
    if (answer.name.isEmpty())
    {
        return std::nullopt;
    }
    return answer;
}

UserPrompts::CustomMaterialAnswer CustomMaterialDialog::answer() const
{
    // getMaterial(): the type, name.trim(), density.getValue(), shearModulus.getValue() (0
    // without a model, which the dialog always has), the group; isAddSelected().
    return {.type                = materialType(),
            .name                = trimmedName(),
            .density             = m_density->value(),
            .inPlaneShearModulus = m_shearModulus->value(),
            .group               = static_cast<MaterialGroup>(m_groupBox->currentData().toInt()),
            .addToDatabase       = m_addBox != nullptr && m_addBox->isChecked()};
}

Material::Type CustomMaterialDialog::materialType() const
{
    if (m_materialType.has_value())
    {
        return *m_materialType;
    }
    return static_cast<Material::Type>(m_typeBox->currentData().toInt());
}

QString CustomMaterialDialog::trimmedName() const
{
    const std::string name = QtStrings::toUtf8(m_nameField->text());
    return QtStrings::fromUtf8(Strings::trim(name));
}

void CustomMaterialDialog::ok()
{
    if (trimmedName().isEmpty())
    {
        return;  // OpenRocket bug 78: OK is disabled then
    }
    // A button that takes no focus (macOS) leaves a spin box's edit pending.
    static_cast<void>(m_bindings.commitAll());
    accept();
}

void CustomMaterialDialog::typeChosen()
{
    setValues(materialType(), 0.0, 0.0);
}

void CustomMaterialDialog::setValues(Material::Type type, double density, double shearModulus)
{
    m_density = m_bindings.make<DoubleBinding>(density, unitGroup(unitGroupId(type)), 0.0);
    // OpenRocket bug 79, as in addFields().
    m_shearModulus =
        m_bindings.make<DoubleBinding>(shearModulus, unitGroup(UnitGroupId::SHEAR_MODULUS), 0.0);
    m_densitySpinner->setBinding(m_density);
    m_densityUnit->setBinding(m_density);
    m_shearModulusSpinner->setBinding(m_shearModulus);
    m_shearModulusUnit->setBinding(m_shearModulus);
}

void CustomMaterialDialog::updateOkEnabled()
{
    // OpenRocket bug 78: no material without a name.
    m_ok->setEnabled(!trimmedName().isEmpty());
}

}  // namespace QtRocket::Gui

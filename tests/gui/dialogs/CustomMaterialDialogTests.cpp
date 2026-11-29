// The dialog "Custom material" (OpenRocket's CustomMaterialDialog, swing gui/dialogs/
// CustomMaterialDialog.java). The texts are messages.properties'; the dialog as each of
// OpenRocket's entry points shows it is pinned by custom_material_dialog_golden_tests.cpp against
// the materials pins.

#include "QtRocket/gui/dialogs/CustomMaterialDialog.h"

#include <optional>
#include <string>
#include <string_view>

#include <QAbstractSpinBox>
#include <QChar>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QFontMetrics>
#include <QLabel>
#include <QLatin1Char>
#include <QLineEdit>
#include <QObject>
#include <QPushButton>
#include <QString>
#include <QStringList>
#include <QTest>
#include <QWidget>
#include <Qt>
#include <QtContainerFwd>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "NextModalDialog.h"
#include "QtRocket/gui/binding/DoubleBinding.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/StyledLabel.h"
#include "QtRocket/gui/widgets/UnitSelector.h"
#include "QtRocket/gui/widgets/UnitSpinBox.h"
#include "QtRocket/material/BuiltinMaterials.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/material/MaterialGroup.h"
#include "QtRocket/material/MaterialStorage.h"
#include "QtRocket/util/BugError.h"
#include "widgets/WidgetTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using CustomMaterialDialogTest = Gui::Test::GuiTest;
using Request                  = UserPrompts::CustomMaterialRequest;
using Answer                   = UserPrompts::CustomMaterialAnswer;

/// The Materials page's New (MaterialEditPanel: "Add a custom material", no material, Add
/// ticked).
[[nodiscard]] Request newMaterialRequest()
{
    return {.title         = QStringLiteral("Add a custom material"),
            .note          = QString(),
            .material      = std::nullopt,
            .copyTypeOnly  = false,
            .addToDatabase = true};
}

/// The Materials page's Edit of the document material @p material ("Edit material", Add not
/// ticked).
[[nodiscard]] Request editRequest(const Material& material)
{
    return {.title         = QStringLiteral("Edit material"),
            .note          = QString(),
            .material      = material,
            .copyTypeOnly  = false,
            .addToDatabase = !material.isDocumentMaterial()};
}

/// A material combo box's "Add custom material" for a component of @p material
/// (MaterialModel.addCustomMaterial(): "Define custom material", only the type taken, Add not
/// ticked).
[[nodiscard]] Request comboRequest(const Material& material)
{
    return {.title         = QStringLiteral("Define custom material"),
            .note          = QString(),
            .material      = material,
            .copyTypeOnly  = true,
            .addToDatabase = false};
}

/// The built-in material named @p name of @p type.
[[nodiscard]] Material builtin(Material::Type type, std::string_view name)
{
    MaterialStorage storage;
    addBuiltinMaterials(storage);
    const std::optional<Material> material = storage.findMaterial(type, name);
    if (!material.has_value())
    {
        ADD_FAILURE() << "no built-in material " << name;
        return Material::newMaterial(type, std::string(name), 1.0, false);
    }
    return *material;
}

/// A document material as the materials pins' page-edit-document dialog edits it.
[[nodiscard]] Material documentMaterial()
{
    return Material::newMaterial(Material::Type::BULK, "DocMat9", 444, 1.5e9, MaterialGroup::METALS,
                                 true, true);
}

/// Chooses the item @p index in @p combo as a user does (offscreen: CLAUDE.md, Traps).
void choose(QComboBox& combo, int index)
{
    combo.setCurrentIndex(index);
    Q_EMIT combo.activated(index);
}

/// Leaves @p text in @p spinBox's editor as a pending edit, which no commit has read yet.
void leavePendingEdit(const UnitSpinBox& spinBox, const QString& text)
{
    QLineEdit* const editor = Gui::Test::editorOf(spinBox);
    ASSERT_NE(editor, nullptr);
    editor->setText(text);
    editor->setModified(true);
}

/// Expects the label @p name of @p dialog to say @p text and to be the buddy of a field.
void expectLabel(const CustomMaterialDialog& dialog, const char* name, const char* text)
{
    const auto* const label = dialog.findChild<QLabel*>(QString::fromLatin1(name));
    ASSERT_NE(label, nullptr) << name;
    EXPECT_EQ(label->text(), QString::fromLatin1(text)) << name;
    EXPECT_NE(label->buddy(), nullptr) << name;
}

/// Expects OK of @p dialog to be disabled with the name @p blank, and to do nothing.
void expectBlankRefused(CustomMaterialDialog& dialog, const QString& blank)
{
    dialog.nameField().setText(blank);
    EXPECT_FALSE(dialog.okButton().isEnabled()) << QtStrings::toUtf8(blank);
    dialog.ok();
    EXPECT_EQ(dialog.result(), QDialog::Rejected) << QtStrings::toUtf8(blank);
}

TEST_F(CustomMaterialDialogTest, ShowsOpenRocketsDialog)
{
    const CustomMaterialDialog dialog(newMaterialRequest());
    EXPECT_EQ(dialog.objectName(), QStringLiteral("CustomMaterialDialog"));
    EXPECT_EQ(dialog.windowTitle(), QStringLiteral("Custom material"));
    EXPECT_EQ(dialog.windowModality(), Qt::ApplicationModal);
    ASSERT_NE(dialog.headingLabel(), nullptr);
    EXPECT_EQ(dialog.headingLabel()->text(), QStringLiteral("<html><b>Add a custom material:"));
    EXPECT_EQ(dialog.headingLabel()->textFormat(), Qt::RichText);
    EXPECT_EQ(dialog.headingLabel()->contentsMargins().left(), CustomMaterialDialog::kParagraphGap);
    EXPECT_EQ(dialog.noteLabel(), nullptr);
    EXPECT_EQ(dialog.nameField().objectName(), QStringLiteral("nameField"));
    EXPECT_EQ(dialog.nameField().text(), QString());
    EXPECT_EQ(
        dialog.nameField().minimumWidth(),
        dialog.nameField().fontMetrics().averageCharWidth() * CustomMaterialDialog::kNameColumns);
    ASSERT_NE(dialog.typeBox(), nullptr);
    EXPECT_EQ(dialog.typeBox()->objectName(), QStringLiteral("typeBox"));
    EXPECT_EQ(dialog.typeValueLabel(), nullptr);
    EXPECT_EQ(dialog.densitySpinner().objectName(), QStringLiteral("densitySpinner"));
    EXPECT_EQ(dialog.densityUnit().objectName(), QStringLiteral("densityUnit"));
    EXPECT_EQ(dialog.shearModulusSpinner().objectName(), QStringLiteral("shearModulusSpinner"));
    EXPECT_EQ(dialog.shearModulusUnit().objectName(), QStringLiteral("shearModulusUnit"));
    EXPECT_EQ(dialog.groupBox().objectName(), QStringLiteral("groupBox"));
    ASSERT_NE(dialog.addBox(), nullptr);
    EXPECT_EQ(dialog.addBox()->objectName(), QStringLiteral("addBox"));
    EXPECT_TRUE(dialog.addBox()->isChecked());
    EXPECT_EQ(dialog.okButton().objectName(), QStringLiteral("okButton"));
    EXPECT_EQ(dialog.okButton().text(), QStringLiteral("OK"));
    EXPECT_TRUE(dialog.okButton().isDefault());
    EXPECT_EQ(dialog.cancelButton().objectName(), QStringLiteral("closeButton"));
    EXPECT_EQ(dialog.cancelButton().text(), QStringLiteral("Cancel"));
    EXPECT_FALSE(dialog.cancelButton().isDefault());
    // The labels, each the buddy of its field.
    expectLabel(dialog, "nameLabel", "Material name:");
    expectLabel(dialog, "typeLabel", "Material type:");
    expectLabel(dialog, "densityLabel", "Material density:");
    expectLabel(dialog, "shearModulusLabel", "In-Plane Shear Modulus (G):");
    expectLabel(dialog, "groupLabel", "Material group:");
}

TEST_F(CustomMaterialDialogTest, StartsAsANewMaterial)
{
    // Without a material: an empty name, Bulk of the three types, 0 g/cm3, 0 GPa, Custom of the
    // 13 groups (MaterialGroup.ALL_GROUPS).
    const CustomMaterialDialog dialog(newMaterialRequest());
    const QComboBox&           types = *dialog.typeBox();
    ASSERT_EQ(types.count(), 3);
    EXPECT_EQ(types.itemText(0), QStringLiteral("Bulk"));
    EXPECT_EQ(types.itemText(1), QStringLiteral("Surface"));
    EXPECT_EQ(types.itemText(2), QStringLiteral("Line"));
    EXPECT_EQ(types.currentIndex(), 0);
    EXPECT_EQ(dialog.materialType(), Material::Type::BULK);
    EXPECT_EQ(dialog.densityBinding()->value(), 0.0);
    EXPECT_EQ(dialog.densitySpinner().text(), QStringLiteral("0"));
    EXPECT_EQ(QtStrings::unitSymbol(dialog.densityUnit().getSelectedUnit()),
              QStringLiteral("g/cm\u00b3"));
    EXPECT_EQ(dialog.shearModulusBinding()->value(), 0.0);
    EXPECT_EQ(QtStrings::unitSymbol(dialog.shearModulusUnit().getSelectedUnit()),
              QStringLiteral("GPa"));
    const QComboBox& groups = dialog.groupBox();
    ASSERT_EQ(groups.count(), 13);
    EXPECT_EQ(groups.itemText(0), QStringLiteral("Metals"));
    EXPECT_EQ(groups.itemText(4), QStringLiteral("Paper Products"));
    EXPECT_EQ(groups.itemText(12), QStringLiteral("Custom"));
    EXPECT_EQ(groups.currentIndex(), 12);
}

TEST_F(CustomMaterialDialogTest, StartsFromTheRequestsMaterial)
{
    // Java: the material's name, its type as a label, its density in the type's group, its shear
    // modulus and group; the request's note one point smaller under the title.
    Request request = editRequest(builtin(Material::Type::BULK, "Birch"));
    request.title   = QStringLiteral("Add a custom material");
    request.note    = QStringLiteral("The built-in materials cannot be modified.");
    const CustomMaterialDialog dialog(request);
    ASSERT_NE(dialog.noteLabel(), nullptr);
    EXPECT_EQ(dialog.noteLabel()->objectName(), QStringLiteral("noteLabel"));
    EXPECT_EQ(dialog.noteLabel()->text(), request.note);
    EXPECT_EQ(dialog.noteLabel()->font().pointSizeF(),
              dialog.font().pointSizeF() + CustomMaterialDialog::kNoteSize);
    EXPECT_EQ(dialog.nameField().text(), QStringLiteral("Birch"));
    EXPECT_EQ(dialog.typeBox(), nullptr);
    ASSERT_NE(dialog.typeValueLabel(), nullptr);
    EXPECT_EQ(dialog.typeValueLabel()->objectName(), QStringLiteral("typeValueLabel"));
    EXPECT_EQ(dialog.typeValueLabel()->text(), QStringLiteral("Bulk"));
    EXPECT_EQ(dialog.densityBinding()->value(), 670.0);
    EXPECT_EQ(dialog.densitySpinner().text(), QStringLiteral("0.67"));
    EXPECT_EQ(dialog.shearModulusBinding()->value(), 0.7e9);
    EXPECT_EQ(dialog.shearModulusSpinner().text(), QStringLiteral("0.7"));
    EXPECT_EQ(dialog.groupBox().currentText(), QStringLiteral("Woods"));
    EXPECT_TRUE(dialog.okButton().isEnabled());
}

TEST_F(CustomMaterialDialogTest, AComboBoxsDialogTakesTheTypeOnly)
{
    const CustomMaterialDialog dialog(
        comboRequest(builtin(Material::Type::LINE, "Thread (heavy-duty)")));
    EXPECT_EQ(dialog.headingLabel()->text(), QStringLiteral("<html><b>Define custom material:"));
    EXPECT_EQ(dialog.nameField().text(), QString());
    EXPECT_EQ(dialog.typeValueLabel()->text(), QStringLiteral("Line"));
    EXPECT_EQ(dialog.materialType(), Material::Type::LINE);
    EXPECT_EQ(dialog.densityBinding()->value(), 0.0);
    EXPECT_EQ(QtStrings::unitSymbol(dialog.densityUnit().getSelectedUnit()), QStringLiteral("g/m"));
    EXPECT_EQ(dialog.shearModulusBinding()->value(), 0.0);
    EXPECT_EQ(dialog.groupBox().currentText(), QStringLiteral("Custom"));
    EXPECT_FALSE(dialog.addBox()->isChecked());
}

TEST_F(CustomMaterialDialogTest, WithoutTitleNoteOrSaveOption)
{
    Request request       = newMaterialRequest();
    request.title         = QString();
    request.addToDatabase = std::nullopt;
    const CustomMaterialDialog dialog(request);
    EXPECT_EQ(dialog.headingLabel(), nullptr);
    EXPECT_EQ(dialog.noteLabel(), nullptr);
    EXPECT_EQ(dialog.addBox(), nullptr);
    dialog.nameField().setText(QStringLiteral("Oak"));
    EXPECT_FALSE(dialog.answer().addToDatabase);
}

TEST_F(CustomMaterialDialogTest, AChoiceOfTypeStartsTheValuesAgain)
{
    // updateDensityModel() and updateShearModulusModel(): 0 again, the density in the new type's
    // unit group, each in its group's default unit; on every choice, also of the type shown.
    const CustomMaterialDialog dialog(newMaterialRequest());
    dialog.densityBinding()->setValue(500);
    dialog.shearModulusBinding()->setValue(2e9);
    choose(*dialog.typeBox(), 1);
    EXPECT_EQ(dialog.materialType(), Material::Type::SURFACE);
    EXPECT_EQ(dialog.densityBinding()->value(), 0.0);
    EXPECT_EQ(QtStrings::unitSymbol(dialog.densityUnit().getSelectedUnit()),
              QStringLiteral("g/m\u00b2"));
    EXPECT_EQ(dialog.densitySpinner().binding(), dialog.densityBinding());
    EXPECT_EQ(dialog.densityUnit().binding(), dialog.densityBinding());
    EXPECT_EQ(dialog.shearModulusBinding()->value(), 0.0);
    EXPECT_EQ(dialog.shearModulusSpinner().binding(), dialog.shearModulusBinding());
    EXPECT_EQ(dialog.shearModulusUnit().binding(), dialog.shearModulusBinding());

    dialog.densityBinding()->setValue(0.05);
    choose(*dialog.typeBox(), 1);
    EXPECT_EQ(dialog.densityBinding()->value(), 0.0);
    EXPECT_EQ(dialog.densitySpinner().text(), QStringLiteral("0"));

    // A change of the type made otherwise, too.
    dialog.densityBinding()->setValue(0.05);
    dialog.typeBox()->setCurrentIndex(2);
    EXPECT_EQ(dialog.densityBinding()->value(), 0.0);
    EXPECT_EQ(QtStrings::unitSymbol(dialog.densityUnit().getSelectedUnit()), QStringLiteral("g/m"));
    EXPECT_EQ(dialog.answer().type, Material::Type::LINE);
}

TEST_F(CustomMaterialDialogTest, OkIsDisabledWhileTheTrimmedNameIsEmpty)
{
    // OpenRocket bug 78: Java accepts an empty or blank name.
    CustomMaterialDialog dialog(newMaterialRequest());
    EXPECT_FALSE(dialog.okButton().isEnabled());
    expectBlankRefused(dialog, QStringLiteral("  "));
    expectBlankRefused(dialog, QStringLiteral("\t"));
    expectBlankRefused(dialog, QStringLiteral(" \r "));
    expectBlankRefused(dialog, QString());
    dialog.nameField().setText(QStringLiteral(" a "));
    EXPECT_TRUE(dialog.okButton().isEnabled());
    // String.trim(): every character at or below U+0020, and nothing else (a no-break space
    // stays).
    const QString noBreakSpace(QChar(0xa0));
    dialog.nameField().setText(QChar(0x01) + QStringLiteral("Oak") + noBreakSpace + QChar(0x1f) +
                               QLatin1Char(' '));
    EXPECT_EQ(dialog.trimmedName(), QStringLiteral("Oak") + noBreakSpace);
    dialog.nameField().setText(noBreakSpace);
    EXPECT_TRUE(dialog.okButton().isEnabled());
}

TEST_F(CustomMaterialDialogTest, TheValuesTakeZeroButNoLess)
{
    // OpenRocket bug 79: Java's shear modulus stops at 1 Pa; the density at 0, as here.
    const CustomMaterialDialog dialog(newMaterialRequest());
    DoubleBinding&             shear = *dialog.shearModulusBinding();
    shear.setValue(1e9);
    shear.setValue(0.0);
    EXPECT_EQ(shear.value(), 0.0);
    shear.setValue(-5.0);
    EXPECT_EQ(shear.value(), 0.0);
    EXPECT_EQ(shear.minimum(), 0.0);
    DoubleBinding& density = *dialog.densityBinding();
    density.setValue(-1.0);
    EXPECT_EQ(density.value(), 0.0);
    EXPECT_EQ(density.minimum(), 0.0);
    choose(*dialog.typeBox(), 2);
    EXPECT_EQ(dialog.shearModulusBinding()->minimum(), 0.0);
    EXPECT_EQ(dialog.densityBinding()->minimum(), 0.0);
}

TEST_F(CustomMaterialDialogTest, TheAnswerIsTheFields)
{
    // getMaterial()'s fields: the type, the trimmed name, the SI values, the group;
    // isAddSelected().
    const CustomMaterialDialog dialog(newMaterialRequest());
    choose(*dialog.typeBox(), 1);
    dialog.nameField().setText(QStringLiteral("  Tyvek  "));
    dialog.densityBinding()->setValue(0.041);
    dialog.shearModulusBinding()->setValue(3e6);
    dialog.groupBox().setCurrentIndex(2);
    dialog.addBox()->setChecked(false);
    EXPECT_EQ(dialog.answer(), (Answer{.type                = Material::Type::SURFACE,
                                       .name                = QStringLiteral("Tyvek"),
                                       .density             = 0.041,
                                       .inPlaneShearModulus = 3e6,
                                       .group               = MaterialGroup::PLASTICS,
                                       .addToDatabase       = false}));
}

TEST_F(CustomMaterialDialogTest, AnUnchangedMaterialAnswersItsOwnFields)
{
    const Material             material = documentMaterial();
    const CustomMaterialDialog dialog(editRequest(material));
    EXPECT_FALSE(dialog.addBox()->isChecked());
    EXPECT_EQ(dialog.answer(), (Answer{.type                = Material::Type::BULK,
                                       .name                = QStringLiteral("DocMat9"),
                                       .density             = 444,
                                       .inPlaneShearModulus = 1.5e9,
                                       .group               = MaterialGroup::METALS,
                                       .addToDatabase       = false}));
}

TEST_F(CustomMaterialDialogTest, OkCommitsAPendingEdit)
{
    // A button that takes no focus (macOS) leaves the spin boxes' edits pending.
    const CustomMaterialDialog dialog(newMaterialRequest());
    dialog.nameField().setText(QStringLiteral("Resin"));
    leavePendingEdit(dialog.densitySpinner(), QStringLiteral("1.2"));
    leavePendingEdit(dialog.shearModulusSpinner(), QStringLiteral("2*1.5"));
    EXPECT_EQ(dialog.densityBinding()->value(), 0.0);
    dialog.okButton().click();
    EXPECT_EQ(dialog.result(), QDialog::Accepted);
    EXPECT_DOUBLE_EQ(dialog.answer().density, 1200.0);
    EXPECT_DOUBLE_EQ(dialog.answer().inPlaneShearModulus, 3e9);
}

TEST_F(CustomMaterialDialogTest, RefusesACustomTypedMaterial)
{
    const Material custom =
        Material::newMaterial(Material::Type::CUSTOM, "Lump", 10, MaterialGroup::CUSTOM, true);
    EXPECT_THROW(static_cast<void>(CustomMaterialDialog(editRequest(custom))), BugError);
}

/// How the dialog is answered.
enum class Way
{
    OK,
    RETURN_IN_THE_NAME,
    CANCEL,
    ESCAPE,
    CLOSE,
    RETURN_WITH_A_BLANK_NAME,
};

/// Types "Resin" as the name (two blanks around it but for RETURN_WITH_A_BLANK_NAME, which leaves
/// blanks only and then presses Escape), 1.25 g/cm3, then answers as @p way says.
struct FillAndAnswer
{
    Way way = Way::OK;

    void operator()(QWidget& widget) const
    {
        auto* const dialog = qobject_cast<CustomMaterialDialog*>(&widget);
        ASSERT_NE(dialog, nullptr);
        QLineEdit& name = dialog->nameField();
        name.setFocus();
        const bool blank = way == Way::RETURN_WITH_A_BLANK_NAME;
        QTest::keyClicks(&name, blank ? QStringLiteral("   ") : QStringLiteral("  Resin  "));
        dialog->densityBinding()->setValue(1250);
        switch (way)
        {
            case Way::OK:
                dialog->okButton().click();
                break;
            case Way::RETURN_IN_THE_NAME:
                QTest::keyClick(&name, Qt::Key_Return);
                break;
            case Way::CANCEL:
                dialog->cancelButton().click();
                break;
            case Way::ESCAPE:
                QTest::keyClick(&name, Qt::Key_Escape);
                break;
            case Way::CLOSE:
                dialog->close();
                break;
            case Way::RETURN_WITH_A_BLANK_NAME:
                QTest::keyClick(&name, Qt::Key_Return);
                EXPECT_TRUE(dialog->isVisible());
                QTest::keyClick(&name, Qt::Key_Escape);
                break;
        }
    }
};

/// The dialog of the page's New, answered as @p way says.
[[nodiscard]] std::optional<Answer> askNew(Way way)
{
    const Gui::Test::NextModalDialog answering(FillAndAnswer{.way = way});
    return CustomMaterialDialog::ask(nullptr, newMaterialRequest());
}

TEST_F(CustomMaterialDialogTest, OkAndReturnAnswerTheFields)
{
    const Answer expected{.type                = Material::Type::BULK,
                          .name                = QStringLiteral("Resin"),
                          .density             = 1250,
                          .inPlaneShearModulus = 0,
                          .group               = MaterialGroup::CUSTOM,
                          .addToDatabase       = true};
    EXPECT_EQ(askNew(Way::OK), expected);
    EXPECT_EQ(askNew(Way::RETURN_IN_THE_NAME), expected);
}

TEST_F(CustomMaterialDialogTest, CancelEscapeAndCloseAnswerNothing)
{
    // GUIUtil.setDisposableDialogOptions(): Escape closes the dialog; okClicked stays false.
    EXPECT_FALSE(askNew(Way::CANCEL).has_value());
    EXPECT_FALSE(askNew(Way::ESCAPE).has_value());
    EXPECT_FALSE(askNew(Way::CLOSE).has_value());
    // Return with a blank name presses no disabled OK (OpenRocket bug 78).
    EXPECT_FALSE(askNew(Way::RETURN_WITH_A_BLANK_NAME).has_value());
}

/// Accepts the dialog behind OK's back, its name still empty.
struct AcceptBlank
{
    void operator()(QWidget& widget) const
    {
        auto* const dialog = qobject_cast<QDialog*>(&widget);
        ASSERT_NE(dialog, nullptr);
        dialog->accept();
    }
};

/// The object names of the widgets of @p dialog that take the focus by Tab, in the order of its
/// focus chain (a spin box's editor as its spin box).
[[nodiscard]] QStringList tabOrder(const CustomMaterialDialog& dialog)
{
    QStringList names;
    for (const QWidget* widget = dialog.nextInFocusChain(); widget != &dialog;
         widget                = widget->nextInFocusChain())
    {
        if ((widget->focusPolicy() & Qt::TabFocus) == 0 || !widget->isEnabled())
        {
            continue;
        }
        const bool editor =
            qobject_cast<const QAbstractSpinBox*>(widget->parentWidget()) != nullptr;
        const QString name = editor ? widget->parentWidget()->objectName() : widget->objectName();
        if (names.isEmpty() || names.back() != name)
        {
            names.append(name);
        }
    }
    return names;
}

TEST_F(CustomMaterialDialogTest, TheFocusGoesThroughTheFieldsInTheirOrder)
{
    // Java's focus order is the panel's, the name field first; the unit selectors take no focus.
    const CustomMaterialDialog dialog(newMaterialRequest());
    dialog.nameField().setText(QStringLiteral("Oak"));
    EXPECT_EQ(tabOrder(dialog),
              (QStringList{QStringLiteral("nameField"), QStringLiteral("typeBox"),
                           QStringLiteral("densitySpinner"), QStringLiteral("shearModulusSpinner"),
                           QStringLiteral("groupBox"), QStringLiteral("addBox"),
                           QStringLiteral("okButton"), QStringLiteral("closeButton")}));
}

TEST_F(CustomMaterialDialogTest, ANamelessAnswerIsNoAnswer)
{
    // UserPrompts::CustomMaterialAnswer's name is never empty.
    const Gui::Test::NextModalDialog accepting(AcceptBlank{});
    EXPECT_FALSE(CustomMaterialDialog::ask(nullptr, newMaterialRequest()).has_value());
}

}  // namespace

}  // namespace QtRocket::Gui

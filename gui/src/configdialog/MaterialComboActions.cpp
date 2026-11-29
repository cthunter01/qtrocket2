#include "QtRocket/gui/configdialog/MaterialComboActions.h"

#include <memory>
#include <optional>

#include <QCoreApplication>
#include <QObject>
#include <QPointer>
#include <QString>

#include "QtRocket/gui/binding/MaterialBinding.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/PreferencesOpener.h"
#include "QtRocket/gui/util/PreferencesTab.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/MaterialComboBox.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui::MaterialComboActions
{

UserPrompts::CustomMaterialRequest customMaterialRequest(const MaterialBinding& binding)
{
    return {
        //: MaterialModel.title.Defcustmat
        .title         = QCoreApplication::translate("QtRocket::Gui::MaterialComboActions",
                                                     "Define custom material"),
        .note          = QString(),
        .material      = binding.value(),
        .copyTypeOnly  = true,
        .addToDatabase = false,
    };
}

MaterialBinding::CustomMaterialFields customMaterialFields(
    const UserPrompts::CustomMaterialAnswer& answer)
{
    return {.name                = QtStrings::toUtf8(answer.name),
            .density             = answer.density,
            .inPlaneShearModulus = answer.inPlaneShearModulus,
            .group               = answer.group,
            .addToApplication    = answer.addToDatabase};
}

void connectComboBox(MaterialComboBox& combo, const GuiServices& services,
                     const OpenRocketDocument& document)
{
    // The combo box is the context: a request it emits reaches a live combo box.
    QObject::connect(
        &combo, &MaterialComboBox::addCustomMaterialRequested, &combo, [box = &combo, services] {
            const QString context = box->objectName();
            Guard::run([box, &services] { addCustomMaterial(*box, services); }, context);
        });
    QObject::connect(&combo, &MaterialComboBox::editMaterialsRequested, &combo,
                     [box = &combo, services, design = &document] {
                         Guard::run(
                             [box, &services, design] { editMaterials(*box, services, *design); },
                             box->objectName());
                     });
}

void addCustomMaterial(MaterialComboBox& combo, const GuiServices& services)
{
    // Java: MaterialModel.addCustomMaterial().
    const std::shared_ptr<MaterialBinding> binding = combo.binding();
    if (!binding->isValid())
    {
        return;  // the components are gone (a TREE or UNDO change) or the dialog is going
    }
    const QPointer<MaterialComboBox>                       alive(&combo);
    const std::optional<UserPrompts::CustomMaterialAnswer> answer =
        services.prompts().askCustomMaterial(combo.window(), customMaterialRequest(*binding));
    // The dialog's event loop may have closed the configuration dialog or changed the tree.
    if (!answer.has_value() || alive.isNull() || !binding->isValid())
    {
        return;
    }
    if (answer->type != binding->getType())
    {
        bug("The custom material dialog answered another type than the combo box's");
    }
    static_cast<void>(binding->addCustomMaterial(customMaterialFields(*answer)));
    // Whatever came of it (a dropped material fires nothing), the combo box shows its binding.
    if (MaterialComboBox* const shown = alive.data(); shown != nullptr)
    {
        shown->refresh();
    }
}

void editMaterials(const MaterialComboBox& combo, const GuiServices& services,
                   const OpenRocketDocument& document)
{
    PreferencesOpener* const opener = services.preferencesOpener();
    if (opener == nullptr || !combo.binding()->isValid())
    {
        return;
    }
    opener->showPreferences(document, PreferencesTab::MATERIALS);
}

}  // namespace QtRocket::Gui::MaterialComboActions

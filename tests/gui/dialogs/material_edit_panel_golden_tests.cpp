// The preferences dialog's Materials page (MaterialEditPanel and its MaterialTableModel) against
// OpenRocket's, from the materials pins (goldens/MaterialsPins.h: MaterialsProbe drives the real
// MaterialEditPanel of real, unshown BasicFrames under xvfb) and the preferences pins
// (dialogs/PreferencesPagePins.h: the page's walk):
// - the tables "new" (a new design) and "document-materials" (user materials in the application
//   and the design): every row with its material, its texts in the default units and whether it
//   is dimmed, the buttons with no selection, with each row selected and with two rows selected
//   (the lowest acts), and the header-click sequences with their sort keys and orders, where
//   OpenRocket draws rows in the wrong colour (bug 77) and QtRocket dims every row by its own
//   material;
// - the page's scenarios (New, Edit, Delete, Revert all), each set up as the probe sets it up and
//   taken through the page's buttons with the dialogs answered as the probe answered them
//   (ScriptedUserPrompts): the state before, the dialogs' requests and the messages, and the state
//   after (the application's user materials, the store's userMaterials node, the built-in
//   materials, each design's components, document materials, saved state and undo, the page's
//   rows of user and document materials and its buttons), QtRocket's where one of OpenRocket's
//   bugs 73-85 changes OpenRocket's (MaterialScenarioPin::expected()).
// - the preferences dialog's Cancel and Reset (preferences-cancel, preferences-reset) through the
//   real dialog (PreferencesDialog, made over the world's services and design as its window's
//   Edit > Preferences makes it, on the Materials tab): the page's steps on the dialog's Materials
//   page, then the dialog's Cancel or the General page's "Reset all preferences", with OpenRocket
//   bugs 82 and 83 fixed (the pins' QtRocket states); the questions their buttons ask, which the
//   probe's steps do not show (it took them without the buttons), are the test's expected
//   differences (unpinnedQuestionLines()).
// The material combo boxes' scenarios are material_combo_actions_golden_tests.cpp's.

#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <functional>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QHeaderView>
#include <QItemSelectionModel>
#include <QModelIndex>
#include <QPushButton>
#include <QString>
#include <QStringList>
#include <QTabWidget>
#include <QTableView>
#include <Qt>
#include <QtContainerFwd>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/GeneralRocketLoader.h"
#include "QtRocket/file/GeneralRocketSaver.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/gui/dialogs/GeneralPreferencesPanel.h"
#include "QtRocket/gui/dialogs/MaterialEditPanel.h"
#include "QtRocket/gui/dialogs/MaterialTableModel.h"
#include "QtRocket/gui/dialogs/PreferencesDialog.h"
#include "QtRocket/gui/util/EnumText.h"
#include "QtRocket/gui/util/PreferencesTab.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/TableSortKeys.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/material/BuiltinMaterials.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/material/MaterialDatabase.h"
#include "QtRocket/material/MaterialGroup.h"
#include "QtRocket/material/MaterialPreferences.h"
#include "QtRocket/material/MaterialStorage.h"
#include "QtRocket/preferences/PreferenceKeys.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/MaterialUse.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/TrapezoidFinSet.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "QtRocket/util/Signal.h"
#include "ScriptedUserPrompts.h"
#include "TestGuiServices.h"
#include "TestTempDir.h"
#include "dialogs/PreferencesPagePins.h"
#include "dialogs/PreferencesPageWalks.h"
#include "goldens/MaterialsPinChecks.h"
#include "goldens/MaterialsPins.h"

namespace QtRocket::Gui
{

namespace
{

using MaterialEditPanelGolden = Gui::Test::GuiTest;
using Gui::Test::ScriptedUserPrompts;
using Gui::Test::TestGuiServices;
using QtRocket::Test::CustomMaterialDialogStatePin;
using QtRocket::Test::MaterialComponentPin;
using QtRocket::Test::MaterialDesignStatePin;
using QtRocket::Test::MaterialMessagePin;
using QtRocket::Test::MaterialPageButtonsPin;
using QtRocket::Test::MaterialPageStatePin;
using QtRocket::Test::MaterialPin;
using QtRocket::Test::MaterialScenarioPin;
using QtRocket::Test::MaterialsStatePin;
using QtRocket::Test::MaterialStepDialogPin;
using QtRocket::Test::MaterialStepPin;
using QtRocket::Test::MaterialTablePin;

using StoreConnections = std::array<Signal<const Material&>::ScopedConnection, 2>;

// ------------------------------------------------------------------------------ the pins

/// The committed materials pins (a failure and null when they cannot be read).
[[nodiscard]] const QtRocket::Test::MaterialsPins* committedPins()
{
    const Result<QtRocket::Test::MaterialsPins>& pins = QtRocket::Test::materialsPins();
    if (!pins.has_value())
    {
        ADD_FAILURE() << pins.error().message;
        return nullptr;
    }
    return &*pins;
}

/// The pins' table @p id (a failure and null for none).
[[nodiscard]] const MaterialTablePin* pinnedTable(std::string_view id)
{
    const QtRocket::Test::MaterialsPins* const pins  = committedPins();
    const MaterialTablePin* const              table = pins == nullptr ? nullptr : pins->table(id);
    if (pins != nullptr && table == nullptr)
    {
        ADD_FAILURE() << "no table " << id;
    }
    return table;
}

/// The pins' scenario @p id (a failure and null for none).
[[nodiscard]] const MaterialScenarioPin* pinnedScenario(std::string_view id)
{
    const QtRocket::Test::MaterialsPins* const pins = committedPins();
    const MaterialScenarioPin* const scenario = pins == nullptr ? nullptr : pins->scenario(id);
    if (pins != nullptr && scenario == nullptr)
    {
        ADD_FAILURE() << "no scenario " << id;
    }
    return scenario;
}

/// The probe's user-defined material of these fields (MaterialsProbe.material()).
[[nodiscard]] Material probeMaterial(Material::Type type, std::string name, double density,
                                     double shearModulus, MaterialGroup group, bool document)
{
    return Material::newMaterial(type, std::move(name), density, shearModulus, group, true,
                                 document);
}

/// The application's material of @p type named @p name (MaterialsProbe.appMaterial()); a failure
/// and a placeholder for none.
[[nodiscard]] Material applicationMaterial(const MaterialStorage& application, Material::Type type,
                                           std::string_view name)
{
    for (const Material& material : application.database(type))
    {
        if (material.getName() == name)
        {
            return material;
        }
    }
    ADD_FAILURE() << "no application material " << name;
    return Material::newMaterial(type, std::string(name), 1, false);
}

// ------------------------------------------------------------------------------ the world

/// The design's nose cone and body tube (MaterialsProbe.nose(), tube(): the stage's first two
/// children).
[[nodiscard]] NoseCone& noseOf(OpenRocketDocument& document)
{
    return dynamic_cast<NoseCone&>(document.getRocket().getChild(0).getChild(0));
}

[[nodiscard]] BodyTube& tubeOf(OpenRocketDocument& document)
{
    return dynamic_cast<BodyTube&>(document.getRocket().getChild(0).getChild(1));
}

/// The application's built-in materials, then the store following them (Databases' static
/// initialiser and the MaterialStorage listener of SwingPreferences).
[[nodiscard]] StoreConnections startApplication(TestGuiServices& services)
{
    addBuiltinMaterials(services.services().materials());
    return storeUserMaterialChanges(services.services().materials(), services.preferences());
}

/// What the page runs in, as the probe's: a fresh application (the built-in materials, no stored
/// user material), the designs of a scenario or a table, each in a window of its own (the open
/// documents), and the page.
class PageWorld
{
public:
    PageWorld() : m_store(startApplication(m_services)) { }
    ~PageWorld()                           = default;
    PageWorld(const PageWorld&)            = delete;
    PageWorld& operator=(const PageWorld&) = delete;
    PageWorld(PageWorld&&)                 = delete;
    PageWorld& operator=(PageWorld&&)      = delete;

    [[nodiscard]] ScriptedUserPrompts& prompts() noexcept { return m_services.prompts(); }
    [[nodiscard]] MaterialStorage&     application() noexcept
    {
        return m_services.services().materials();
    }
    [[nodiscard]] const MaterialStorage& application() const noexcept
    {
        return m_services.services().materials();
    }
    [[nodiscard]] const Preferences& preferences() const noexcept
    {
        return m_services.services().preferences();
    }

    /// MaterialsProbe.newDesign() as the design @p name: a new rocket whose stage holds the nose
    /// cone "Nose" and the body tube "Tube".
    OpenRocketDocument& addNewDesign(std::string name)
    {
        QtRocket::Test::MaterialsScenarioDesign built(false);
        return addDesign(std::move(name), std::move(built.document));
    }

    /// MaterialsProbe.reload(): @p built saved as @p fileName in the world's directory and opened
    /// again as the design @p name, its file set and saved.
    OpenRocketDocument& addReloadedDesign(std::string name, OpenRocketDocument& built,
                                          std::string_view fileName)
    {
        const std::filesystem::path file = m_directory.resolve(fileName);
        GeneralRocketSaver          saver(m_services.preferences());
        const Result<void>          saved = saver.save(file, built);
        EXPECT_TRUE(saved.has_value()) << (saved ? std::string() : saved.error().toString());
        const GeneralRocketLoader loader(m_services.services().loadingContext());
        Result<LoadedDocument>    loaded = loader.load(file);
        if (!loaded.has_value())
        {
            ADD_FAILURE() << loaded.error().toString();
            return addNewDesign(std::move(name));
        }
        loaded->document->setFile(file);
        loaded->document->setSaved(true);
        return addDesign(std::move(name), std::move(loaded->document));
    }

    /// The design @p name (a failure and the first for none).
    [[nodiscard]] OpenRocketDocument& design(std::string_view name) const
    {
        for (const auto& [designName, document] : m_designs)
        {
            if (designName == name)
            {
                return *document;
            }
        }
        ADD_FAILURE() << "no design " << name;
        return *m_designs.front().second;
    }

    /// The open documents: the designs in their order.
    [[nodiscard]] std::vector<OpenRocketDocument*> openDocuments() const
    {
        std::vector<OpenRocketDocument*> documents;
        documents.reserve(m_designs.size());
        for (const auto& design : m_designs)
        {
            documents.push_back(design.second.get());
        }
        return documents;
    }

    /// The page of the design @p name (Java: new MaterialEditPanel(document)).
    MaterialEditPanel& makePage(std::string_view name)
    {
        m_page = std::make_unique<MaterialEditPanel>(
            design(name), m_services.services().materials(), m_services.prompts(),
            [this] { return openDocuments(); }, nullptr);
        return *m_page;
    }

    /// The real preferences dialog of the design @p name's window on its Materials tab, over the
    /// world's services (the application's store, materials and prompts) with the world's designs
    /// as its open documents, as WindowManager::showPreferences() makes it (no design view); not
    /// shown. The page is its Materials page from then on.
    PreferencesDialog& makeDialog(std::string_view name)
    {
        m_dialog = std::make_unique<PreferencesDialog>(
            m_services.services(), design(name), PreferencesDialog::RocketPanels(),
            GeneralPreferencesPanel::Environment{
                .defaultUserThrustCurveDirectory = std::nullopt,
                .defaultUserComponentDirectory   = std::nullopt,
                .openDocuments                   = [this] { return openDocuments(); }},
            PreferencesTab::MATERIALS, nullptr);
        return *m_dialog;
    }

    /// makeDialog()'s dialog (which must have been made).
    [[nodiscard]] PreferencesDialog& dialog() const noexcept { return *m_dialog; }

    /// The page: the dialog's Materials page once makeDialog() made the dialog (a new one after
    /// "Reset all preferences"), else makePage()'s.
    [[nodiscard]] MaterialEditPanel& page() const noexcept
    {
        return m_dialog != nullptr ? *m_dialog->materialsPage() : *m_page;
    }

private:
    OpenRocketDocument& addDesign(std::string name, std::unique_ptr<OpenRocketDocument> document)
    {
        m_designs.emplace_back(std::move(name), std::move(document));
        return *m_designs.back().second;
    }

    TestGuiServices                                                          m_services;
    StoreConnections                                                         m_store;
    QtRocket::Test::TempDir                                                  m_directory;
    std::vector<std::pair<std::string, std::unique_ptr<OpenRocketDocument>>> m_designs;
    std::unique_ptr<MaterialEditPanel>                                       m_page;
    /// Last: it goes first, before the designs its Materials page shows.
    std::unique_ptr<PreferencesDialog> m_dialog;
};

// ------------------------------------------------------------------------------ the states

/// The built-in materials no longer in @p application ("BULK Aluminum"), as the probe's
/// missingBuiltins(): a built-in material counts as there when the application holds it, built-in.
[[nodiscard]] std::vector<std::string> missingBuiltins(const MaterialStorage& application)
{
    MaterialStorage builtins;
    addBuiltinMaterials(builtins);
    std::vector<std::string> missing;
    for (const Material::Type type :
         {Material::Type::BULK, Material::Type::SURFACE, Material::Type::LINE})
    {
        for (const Material& builtin : builtins.database(type))
        {
            const MaterialDatabase& database = application.database(type);
            const int               index    = database.indexOf(builtin);
            if (index < 0 || database.get(static_cast<std::size_t>(index)).isUserDefined())
            {
                missing.push_back(std::string(toString(type)) + " " + builtin.getName());
            }
        }
    }
    return missing;
}

/// The store's userMaterials node as "key=value" lines, sorted.
[[nodiscard]] std::vector<std::string> storedMaterialLines(const Preferences& preferences)
{
    std::vector<std::string> lines;
    const Preferences* const node = preferences.findNode(PreferenceKeys::kUserMaterialsNode);
    if (node == nullptr)
    {
        return lines;
    }
    for (const std::string& key : node->keys())
    {
        lines.push_back(key + "=" + node->get(key).value_or(""));
    }
    return lines;
}

/// The components of @p document the pins' @p pins name, in their order (a failure for a
/// component missing or of another class).
[[nodiscard]] std::vector<const RocketComponent*> pinnedComponents(
    const OpenRocketDocument& document, const std::vector<MaterialComponentPin>& pins)
{
    std::vector<const RocketComponent*> components;
    for (const MaterialComponentPin& pin : pins)
    {
        const RocketComponent* found = nullptr;
        for (const RocketComponent& component : document.getRocket().subtree())
        {
            if (component.getName() == pin.name)
            {
                found = &component;
                break;
            }
        }
        if (found == nullptr)
        {
            ADD_FAILURE() << "no component " << pin.name;
            continue;
        }
        EXPECT_EQ(className(found->kind()), pin.className) << pin.name;
        components.push_back(found);
    }
    return components;
}

/// The number of components of @p document that have a material.
[[nodiscard]] std::size_t componentsWithMaterials(const OpenRocketDocument& document)
{
    std::size_t count = 0;
    for (const RocketComponent& component : document.getRocket().subtree())
    {
        if (!MaterialUse::materialsOf(component).empty())
        {
            ++count;
        }
    }
    return count;
}

/// @p document's state as lines: the components with materials, each material slot, the
/// document materials, the file, the saved state and the undo (as @p pin's components name them).
[[nodiscard]] std::vector<std::string> designLines(const OpenRocketDocument&     document,
                                                   const MaterialDesignStatePin& pin)
{
    std::vector<std::string> lines{"components with materials: " +
                                   std::to_string(componentsWithMaterials(document))};
    std::ranges::copy(QtRocket::Test::componentMaterialLines(
                          pinnedComponents(document, pin.components), pin.components),
                      std::back_inserter(lines));
    for (const std::string& line : QtRocket::Test::documentMaterialLines(document))
    {
        lines.push_back("document material " + line);
    }
    const std::optional<std::filesystem::path>& file = document.getFile();
    lines.push_back("file " + (file.has_value() ? pathToUtf8(file->filename()) : "(none)"));
    lines.push_back(std::string("saved ") + (document.isSaved() ? "true" : "false"));
    lines.push_back(std::string("undo ") + (document.isUndoAvailable() ? "available" : "none"));
    if (document.isUndoAvailable())
    {
        lines.push_back("undo description " + document.getUndoDescription().value_or("(none)"));
    }
    return lines;
}

/// The pins' design state @p pin as designLines() writes a design's.
[[nodiscard]] std::vector<std::string> pinnedDesignLines(const MaterialDesignStatePin& pin)
{
    std::vector<std::string> lines{"components with materials: " +
                                   std::to_string(pin.components.size())};
    std::ranges::copy(QtRocket::Test::pinnedComponentMaterialLines(pin.components),
                      std::back_inserter(lines));
    for (const std::string& line : QtRocket::Test::materialPinLines(pin.documentMaterials))
    {
        lines.push_back("document material " + line);
    }
    lines.push_back("file " + pin.file.value_or("(none)"));
    lines.push_back(std::string("saved ") + (pin.saved ? "true" : "false"));
    lines.push_back(std::string("undo ") + (pin.undoAvailable ? "available" : "none"));
    if (pin.undoAvailable)
    {
        lines.push_back("undo description " + pin.undoDescription.value_or("(none)"));
    }
    return lines;
}

/// Expects @p document to be in the pins' state @p pin.
void expectDesignState(const OpenRocketDocument& document, const MaterialDesignStatePin& pin,
                       std::string_view label)
{
    EXPECT_EQ(designLines(document, pin), pinnedDesignLines(pin))
        << label << ", design " << pin.name;
}

/// The page's rows of user-defined and document materials as lines: "<model row>: <the material
/// with its flags> | <its texts>".
[[nodiscard]] std::vector<std::string> userRowLines(const MaterialEditPanel& page)
{
    std::vector<std::string>  lines;
    const MaterialTableModel& model = page.model();
    for (std::size_t index = 0; index < model.snapshot().size(); ++index)
    {
        const Material& material = model.snapshot()[index];
        if (!material.isUserDefined() && !material.isDocumentMaterial())
        {
            continue;
        }
        std::string line =
            std::to_string(index) + ": " + QtRocket::Test::materialStateLine(material, true);
        const int row = model.rowOfSnapshot(index);
        for (int column = 0; column < MaterialTableModel::kColumnCount; ++column)
        {
            line += " | " + QtStrings::toUtf8(model.cellText(row, column));
        }
        lines.push_back(std::move(line));
    }
    return lines;
}

/// The pins' rows of user-defined and document materials, as userRowLines() writes them.
[[nodiscard]] std::vector<std::string> pinnedUserRowLines(const MaterialPageStatePin& pin)
{
    std::vector<std::string> lines;
    for (const auto& row : pin.userRows)
    {
        std::string line =
            std::to_string(row.model) + ": " + QtRocket::Test::materialPinLine(row.material);
        for (const std::string& text : row.texts)
        {
            line += " | " + text;
        }
        lines.push_back(std::move(line));
    }
    return lines;
}

/// The enabled states of the page's four buttons.
[[nodiscard]] MaterialPageButtonsPin buttonsOf(const MaterialEditPanel& page)
{
    return {.addEnabled       = page.addButton().isEnabled(),
            .editEnabled      = page.editButton().isEnabled(),
            .deleteEnabled    = page.deleteButton().isEnabled(),
            .revertAllEnabled = page.revertButton().isEnabled()};
}

/// The buttons as text, for a failure's message.
[[nodiscard]] std::string buttonsText(const MaterialPageButtonsPin& buttons)
{
    return std::string("New=") + (buttons.addEnabled ? "on" : "off") +
           " Edit=" + (buttons.editEnabled ? "on" : "off") +
           " Delete=" + (buttons.deleteEnabled ? "on" : "off") +
           " Revert all=" + (buttons.revertAllEnabled ? "on" : "off");
}

/// Expects @p page to be in the pins' state @p pin.
void expectPageState(const MaterialEditPanel& page, const MaterialPageStatePin& pin,
                     std::string_view label)
{
    SCOPED_TRACE(std::string(label) + ", the page");
    EXPECT_EQ(page.model().snapshot().size(), pin.rowCount);
    EXPECT_EQ(static_cast<std::size_t>(page.model().rowCount()), pin.rowCount);
    EXPECT_EQ(userRowLines(page), pinnedUserRowLines(pin));
    EXPECT_EQ(buttonsText(buttonsOf(page)), buttonsText(pin.buttons));
    EXPECT_EQ(page.selectedRow() >= 0, pin.selection);
}

/// Expects @p world (its application, store, designs and, with @p page, its page) to be in the
/// pins' state @p state.
void expectState(const PageWorld& world, const MaterialEditPanel* page,
                 const MaterialsStatePin& state, std::string_view label)
{
    SCOPED_TRACE(label);
    EXPECT_EQ(QtRocket::Test::applicationMaterialLines(world.application()),
              QtRocket::Test::materialPinLines(state.application));
    EXPECT_EQ(missingBuiltins(world.application()), state.missingBuiltins);
    EXPECT_EQ(storedMaterialLines(world.preferences()), state.preferences);
    for (const MaterialDesignStatePin& design : state.designs)
    {
        expectDesignState(world.design(design.name), design, label);
    }
    if (page != nullptr && state.page.has_value())
    {
        expectPageState(*page, *state.page, label);
    }
}

// ------------------------------------------------------------------------------ the steps

/// Selects the first row of the material named @p name, alone (MaterialsProbe.select()).
void selectMaterial(const MaterialEditPanel& page, std::string_view name)
{
    const MaterialTableModel& model = page.model();
    for (int row = 0; row < model.rowCount(); ++row)
    {
        if (model.material(row).getName() == name)
        {
            page.table().selectRow(row);
            return;
        }
    }
    ADD_FAILURE() << "no row " << name;
}

/// The answer of the probe's custom material dialog @p dialog: the fields it set, the others as
/// the dialog showed them (@p type for a dialog that shows its material's type), nullopt after
/// Cancel. A shear modulus set to 0 stays 0 (OpenRocket bug 79: Java's field makes it 1 Pa).
[[nodiscard]] std::optional<UserPrompts::CustomMaterialAnswer> answerOf(
    const MaterialStepDialogPin& dialog, std::optional<Material::Type> type)
{
    if (dialog.given.button != "OK")
    {
        return std::nullopt;
    }
    const CustomMaterialDialogStatePin& filled = dialog.filled;
    return UserPrompts::CustomMaterialAnswer{
        .type    = dialog.given.type.value_or(type.value_or(Material::Type::BULK)),
        .name    = QtStrings::fromUtf8(dialog.given.name.value_or(filled.name)).trimmed(),
        .density = dialog.given.density.value_or(filled.density.value),
        .inPlaneShearModulus = dialog.given.shear.value_or(filled.shear.value),
        .group = dialog.given.group.value_or(QtRocket::Test::materialGroupNamed(filled.group)),
        .addToDatabase = dialog.given.add.value_or(filled.add.value_or(false)),
    };
}

/// The text of a double as the lines below write it.
[[nodiscard]] std::string numberText(double value)
{
    return QtStrings::toUtf8(QtStrings::javaDoubleText(value));
}

/// @p value as text: "true", "false" or "(none)".
[[nodiscard]] std::string_view optionalText(std::optional<bool> value)
{
    if (!value.has_value())
    {
        return "(none)";
    }
    return *value ? "true" : "false";
}

/// What @p request makes the custom material dialog show, as lines.
[[nodiscard]] std::vector<std::string> requestLines(
    const UserPrompts::CustomMaterialRequest& request)
{
    std::vector<std::string> lines{
        "heading <html><b>" + QtStrings::toUtf8(request.title) + ":",
        "note " +
            (request.note.isEmpty() ? std::string("(none)") : QtStrings::toUtf8(request.note)),
        std::string("only the type ") + (request.copyTypeOnly ? "true" : "false"),
        "add " + std::string(optionalText(request.addToDatabase))};
    if (!request.material.has_value())
    {
        // A new material: the type combo box, nothing named, nothing dense, the group Custom.
        lines.insert(lines.end(),
                     {"type combo", "name ", "density 0.0", "shear 0.0", "group Custom"});
        return lines;
    }
    const Material& material = *request.material;
    lines.insert(lines.end(),
                 {"type label " + QtStrings::toUtf8(enumText(material.getType())),
                  "name " + material.getName(), "density " + numberText(material.getDensity()),
                  "shear " + numberText(material.getInPlaneShearModulus()),
                  "group " + QtStrings::toUtf8(enumText(material.getGroup()))});
    return lines;
}

/// The pins' dialog state @p shown, as requestLines() writes a request's.
[[nodiscard]] std::vector<std::string> shownLines(const CustomMaterialDialogStatePin& shown)
{
    return {"heading " + shown.heading,
            "note " + shown.note.value_or("(none)"),
            "only the type false",
            "add " + std::string(optionalText(shown.add)),
            shown.typeCombo.has_value() ? std::string("type combo")
                                        : "type label " + shown.typeLabel.value_or(""),
            "name " + shown.name,
            "density " + numberText(shown.density.value),
            "shear " + numberText(shown.shear.value),
            "group " + shown.group};
}

/// @p message without each of @p lines (once each; a failure for one it does not hold).
[[nodiscard]] std::string withoutLines(std::string message, const std::vector<std::string>& lines)
{
    for (const std::string& line : lines)
    {
        const std::size_t at = message.find(line);
        if (at == std::string::npos)
        {
            ADD_FAILURE() << "the message " << message << " lists no " << line;
            continue;
        }
        message.erase(at, line.size());
    }
    return message;
}

/// @p prompt, a message or a yes/no question the page asked, as lines: its kind and buttons, its
/// title, its severity and its text.
[[nodiscard]] std::vector<std::string> promptLines(const ScriptedUserPrompts::Prompt& prompt)
{
    std::vector<std::string> lines;
    if (prompt.kind == ScriptedUserPrompts::Kind::YES_NO)
    {
        lines.emplace_back("question Yes|No");
    }
    else if (prompt.kind == ScriptedUserPrompts::Kind::DISCARD_CHANGES)
    {
        lines.emplace_back("discard question");
    }
    else
    {
        lines.emplace_back(prompt.kind == ScriptedUserPrompts::Kind::MESSAGE ? "message OK"
                                                                             : "another prompt");
    }
    lines.push_back("title " + QtStrings::toUtf8(prompt.title));
    for (const QString& text : prompt.texts)
    {
        lines.push_back("text " + QtStrings::toUtf8(text));
    }
    return lines;
}

/// The pins' message @p pinned as promptLines() writes a prompt's, an in-use message's text
/// without its design lines.
[[nodiscard]] std::vector<std::string> pinnedMessageLines(const MaterialMessagePin& pinned)
{
    std::string buttons;
    for (const std::string& button : pinned.buttons)
    {
        buttons += (buttons.empty() ? "" : "|") + button;
    }
    return {(pinned.templateKey.has_value() ? "message " : "question ") + buttons,
            "title " + pinned.title, "text " + pinned.messageType,
            "text " + withoutLines(pinned.message, pinned.lines)};
}

/// The messages the page should show in @p step of @p scenario: QtRocket's own where the pins
/// give them (bugs 80 and 84), else OpenRocket's.
[[nodiscard]] std::vector<MaterialMessagePin> expectedMessages(const MaterialScenarioPin& scenario,
                                                               const MaterialStepPin&     step)
{
    if (!scenario.qtRocketDialogs.empty())
    {
        return scenario.qtRocketDialogs;
    }
    std::vector<MaterialMessagePin> messages;
    for (const MaterialStepDialogPin& dialog : step.dialogs)
    {
        if (dialog.kind == MaterialStepDialogPin::Kind::MESSAGE)
        {
            messages.push_back(dialog.message);
        }
    }
    return messages;
}

/// The custom material dialog of @p step, null for none.
[[nodiscard]] const MaterialStepDialogPin* customMaterialDialogOf(const MaterialStepPin& step)
{
    for (const MaterialStepDialogPin& dialog : step.dialogs)
    {
        if (dialog.kind == MaterialStepDialogPin::Kind::CUSTOM_MATERIAL)
        {
            return &dialog;
        }
    }
    return nullptr;
}

/// The button of @p page that takes the action @p action (a failure and New for another).
[[nodiscard]] QPushButton& buttonOfAction(const MaterialEditPanel& page, std::string_view action)
{
    if (action == "Edit")
    {
        return page.editButton();
    }
    if (action == "Delete")
    {
        return page.deleteButton();
    }
    if (action == "Revert all")
    {
        return page.revertButton();
    }
    EXPECT_EQ(action, "New");
    return page.addButton();
}

/// Queues the answers of @p step's dialogs on @p prompts: its custom material dialog's (for a
/// material of @p type) and Revert all's question.
void scriptStep(ScriptedUserPrompts& prompts, const MaterialStepPin& step,
                std::optional<Material::Type> type)
{
    if (const MaterialStepDialogPin* const dialog = customMaterialDialogOf(step); dialog != nullptr)
    {
        prompts.answerCustomMaterial(answerOf(*dialog, type));
    }
    if (step.action == "Revert all")
    {
        ASSERT_EQ(step.dialogs.size(), 1U);
        prompts.answerYesNo(step.dialogs.front().message.pressed == "Yes");
    }
}

/// Expects the custom material dialog of @p step to have been asked once more than @p asked
/// times, as the pins' dialog shows it, about the material @p selected for an Edit.
void expectRequestOfStep(PageWorld& world, const MaterialStepPin& step, std::size_t asked,
                         const std::optional<Material>& selected)
{
    const MaterialStepDialogPin* const dialog = customMaterialDialogOf(step);
    if (dialog == nullptr)
    {
        return;
    }
    ASSERT_EQ(world.prompts().customMaterialRequests().size(), asked + 1);
    const UserPrompts::CustomMaterialRequest& request =
        world.prompts().customMaterialRequests().back();
    EXPECT_EQ(requestLines(request), shownLines(dialog->shown));
    if (step.action == "Edit")
    {
        EXPECT_EQ(request.material, selected);
    }
}

/// Expects the messages and questions the page showed since the first @p prompted prompts to be
/// those of @p step of @p scenario.
void expectMessagesOfStep(PageWorld& world, const MaterialScenarioPin& scenario,
                          const MaterialStepPin& step, std::size_t prompted)
{
    std::vector<std::string> shown;
    for (std::size_t index = prompted; index < world.prompts().prompts().size(); ++index)
    {
        const ScriptedUserPrompts::Prompt& prompt = world.prompts().prompts()[index];
        if (prompt.kind != ScriptedUserPrompts::Kind::CUSTOM_MATERIAL)
        {
            std::ranges::copy(promptLines(prompt), std::back_inserter(shown));
        }
    }
    std::vector<std::string> expected;
    for (const MaterialMessagePin& message : expectedMessages(scenario, step))
    {
        std::ranges::copy(pinnedMessageLines(message), std::back_inserter(expected));
    }
    // An in-use message: its design lines compared as a set.
    std::vector<std::string> designLines;
    for (const MaterialMessagePin& message : expectedMessages(scenario, step))
    {
        designLines.insert(designLines.end(), message.lines.begin(), message.lines.end());
    }
    for (std::string& line : shown)
    {
        if (line.starts_with("text <html>"))
        {
            line = withoutLines(line, designLines);
        }
    }
    EXPECT_EQ(shown, expected);
}

/// Takes @p step of @p scenario through @p world's page: selects its target, scripts its dialogs
/// as the probe answered them, clicks its button, and expects the dialog's request and the
/// messages of the pins.
void takeStep(PageWorld& world, const MaterialScenarioPin& scenario, const MaterialStepPin& step)
{
    SCOPED_TRACE(step.action + " " + step.target.value_or(""));
    const MaterialEditPanel& page = world.page();
    if (step.target.has_value())
    {
        selectMaterial(page, *step.target);
    }
    const std::optional<Material> selected = page.selectedMaterial();
    scriptStep(world.prompts(), step,
               selected.has_value() ? std::optional(selected->getType()) : std::nullopt);
    const std::size_t prompted = world.prompts().prompts().size();
    const std::size_t asked    = world.prompts().customMaterialRequests().size();
    buttonOfAction(page, step.action).click();
    expectRequestOfStep(world, step, asked, selected);
    expectMessagesOfStep(world, scenario, step, prompted);
}

/// How a scenario's designs are made (MaterialsProbe's scenario methods before their page).
using SetUp = std::function<void(PageWorld&)>;

/// What a scenario does with its page before its steps, or checks after them.
using PageStep = std::function<void(const MaterialEditPanel&)>;

/// What a scenario does besides its steps.
struct ScenarioOptions
{
    /// Prepares the page before the state before is compared (none by default).
    PageStep beforeSteps;
    /// Checks the page after the steps against the scenario (none by default).
    std::function<void(const MaterialEditPanel&, const MaterialScenarioPin&)> afterSteps;
};

/// Gives each design of @p world the saved state the pins' @p state gives it.
void giveSavedStates(const PageWorld& world, const MaterialsStatePin& state)
{
    for (const MaterialDesignStatePin& design : state.designs)
    {
        world.design(design.name).setSaved(design.saved);
    }
}

/// Runs the pins' scenario @p id: @p setUp makes its designs, each is given the saved state the
/// pins' state before gives it, the page of its design is made; then the state before, the steps
/// and the state after are compared with the pins', as @p options says.
void runScenario(std::string_view id, const SetUp& setUp, const ScenarioOptions& options = {})
{
    const MaterialScenarioPin* const scenario = pinnedScenario(id);
    ASSERT_NE(scenario, nullptr);
    ASSERT_TRUE(scenario->page.has_value());
    const std::string pageDesign = scenario->page.value_or("");
    PageWorld         world;
    setUp(world);
    giveSavedStates(world, scenario->before);
    const MaterialEditPanel& page = world.makePage(pageDesign);
    if (options.beforeSteps)
    {
        options.beforeSteps(page);
    }
    expectState(world, &page, scenario->before, "before");
    for (const MaterialStepPin& step : scenario->steps)
    {
        takeStep(world, *scenario, step);
    }
    expectState(world, &page, scenario->expected(), scenario->qtRocket ? "QtRocket" : "after");
    if (options.afterSteps)
    {
        options.afterSteps(page, *scenario);
    }
    if (scenario->afterUndo.has_value())
    {
        world.design(pageDesign).undo();
        expectState(world, nullptr, *scenario->afterUndo, "after the undo");
    }
}

// ------------------------------------------------------------------------------ the set-ups

/// A new design "A" (the New scenarios, delete-application-unused's base, ...).
void newDesignA(PageWorld& world)
{
    world.addNewDesign("A");
}

/// MaterialsProbe.sharedDocumentMaterialDesign() as the design A: its nose cone and body tube
/// hold the document material MyMat.
void sharedDocumentMaterialDesign(PageWorld& world)
{
    OpenRocketDocument& design = world.addNewDesign("A");
    const Material      myMat =
        probeMaterial(Material::Type::BULK, "MyMat", 500, 0, MaterialGroup::CUSTOM, true);
    noseOf(design).setMaterial(myMat);
    tubeOf(design).setMaterial(myMat);
}

/// Two designs "1" and "2" whose tube (1) and nose (2) hold the application user material
/// @p material.
void sharedApplicationMaterialDesigns(PageWorld& world, const Material& material)
{
    OpenRocketDocument& first  = world.addNewDesign("1");
    OpenRocketDocument& second = world.addNewDesign("2");
    world.application().addMaterial(material);
    tubeOf(first).setMaterial(material);
    noseOf(second).setMaterial(material);
}

/// revert-all's and revert-all-no's design: a document material on the tube and one unused, an
/// application user material on the nose and one unused.
void revertAllDesign(PageWorld& world)
{
    OpenRocketDocument& design = world.addNewDesign("A");
    tubeOf(design).setMaterial(
        probeMaterial(Material::Type::BULK, "DocMat6", 650, 0, MaterialGroup::CUSTOM, true));
    design.getDocumentMaterials().addMaterial(
        probeMaterial(Material::Type::SURFACE, "UnusedDoc6", 0.02, 0, MaterialGroup::CUSTOM, true));
    const Material used =
        probeMaterial(Material::Type::BULK, "UserMat6", 610, 0, MaterialGroup::WOODS, false);
    world.application().addMaterial(used);
    noseOf(design).setMaterial(used);
    world.application().addMaterial(
        probeMaterial(Material::Type::LINE, "Unused6", 0.003, 0, MaterialGroup::OTHER, false));
}

// ------------------------------------------------------------------------------ the tables

/// The page over the pins' table @p table's set-up (a new design A, the application's and the
/// design's materials it adds) in @p world.
MaterialEditPanel& tablePage(PageWorld& world, const MaterialTablePin& table)
{
    OpenRocketDocument& design = world.addNewDesign("A");
    for (const MaterialPin& material : table.setupApplication)
    {
        EXPECT_TRUE(world.application().addMaterial(material.material())) << material.name;
    }
    for (const MaterialPin& material : table.setupDocument)
    {
        EXPECT_TRUE(design.getDocumentMaterials().addMaterial(material.material()))
            << material.name;
    }
    return world.makePage("A");
}

/// The rows of @p model as lines: each row's material with its flags, its texts and whether it is
/// dimmed.
[[nodiscard]] std::vector<std::string> tableRowLines(const MaterialTableModel& model)
{
    std::vector<std::string> lines;
    for (int row = 0; row < model.rowCount(); ++row)
    {
        std::string line = QtRocket::Test::materialStateLine(model.material(row), true);
        for (int column = 0; column < model.columnCount(); ++column)
        {
            line += " | " + QtStrings::toUtf8(model.cellText(row, column));
        }
        lines.push_back(line + (model.isDimmed(row) ? " | dimmed" : ""));
    }
    return lines;
}

/// The pins' rows of @p table as tableRowLines() writes a model's (unsorted, OpenRocket greys
/// exactly the built-in rows too).
[[nodiscard]] std::vector<std::string> pinnedTableRowLines(const MaterialTablePin& table)
{
    std::vector<std::string> lines;
    for (const auto& row : table.rows)
    {
        std::string line = QtRocket::Test::materialPinLine(row.material);
        for (const std::string& text : row.texts)
        {
            line += " | " + text;
        }
        lines.push_back(line + (row.grey ? " | dimmed" : ""));
    }
    return lines;
}

/// The texts of @p model's header.
[[nodiscard]] std::vector<std::string> headerLines(const MaterialTableModel& model)
{
    std::vector<std::string> columns;
    for (int column = 0; column < model.columnCount(); ++column)
    {
        columns.push_back(QtStrings::toUtf8(
            model.headerData(column, Qt::Horizontal, Qt::DisplayRole).toString()));
    }
    return columns;
}

/// Expects the page's columns and rows (unsorted) to be the pins' @p table's.
void expectTableRows(const MaterialEditPanel& page, const MaterialTablePin& table)
{
    EXPECT_EQ(headerLines(page.model()), table.columns);
    EXPECT_EQ(tableRowLines(page.model()), pinnedTableRowLines(table));
}

/// Expects the page's buttons with no selection, with each row selected alone and with the pins'
/// two rows selected to be the pins' @p table's (the table unsorted: a row is its model row).
void expectTableButtons(const MaterialEditPanel& page, const MaterialTablePin& table)
{
    EXPECT_EQ(buttonsText(buttonsOf(page)), buttonsText(table.noSelection));
    ASSERT_EQ(table.rowSelected.size(), table.rows.size());
    for (std::size_t index = 0; index < table.rowSelected.size(); ++index)
    {
        page.table().selectRow(static_cast<int>(index));
        EXPECT_EQ(buttonsText(buttonsOf(page)), buttonsText(table.rowSelected[index]))
            << "row " << index;
    }
    page.table().clearSelection();
    for (const std::size_t row : table.multipleSelected)
    {
        page.table().selectionModel()->select(
            page.model().index(static_cast<int>(row), 0),
            QItemSelectionModel::Select | QItemSelectionModel::Rows);
    }
    EXPECT_EQ(page.selectedRow(), static_cast<int>(table.multipleActing));
    EXPECT_EQ(buttonsText(buttonsOf(page)), buttonsText(table.multipleButtons));
    page.table().clearSelection();
}

/// The sort keys of @p model as the pins write them.
[[nodiscard]] std::vector<QtRocket::Test::MaterialSortKeyPin> sortKeyPins(
    const MaterialTableModel& model)
{
    std::vector<QtRocket::Test::MaterialSortKeyPin> keys;
    for (const TableSortKeys::SortKey& key : model.sortKeys().keys())
    {
        keys.push_back({.column    = static_cast<std::size_t>(key.column),
                        .ascending = key.order == TableSortKeys::SortOrder::ASCENDING});
    }
    return keys;
}

/// The snapshot row of each of @p model's rows.
[[nodiscard]] std::vector<std::size_t> rowOrder(const MaterialTableModel& model)
{
    std::vector<std::size_t> order;
    for (int row = 0; row < model.rowCount(); ++row)
    {
        order.push_back(model.snapshotRow(row));
    }
    return order;
}

/// The rows of @p model, sorted as @p sort of @p table, whose dimming is not their own material's
/// (OpenRocket bug 77's fix) or does not differ from OpenRocket's exactly in the pins' rows of the
/// wrong colour, each as "row <row>"; none is right.
[[nodiscard]] std::vector<std::string> dimmingMismatches(
    const MaterialTableModel& model, const MaterialTablePin& table,
    const QtRocket::Test::MaterialSortPin& sort)
{
    std::vector<std::string> mismatches;
    for (int row = 0; row < model.rowCount(); ++row)
    {
        const auto view = static_cast<std::size_t>(row);
        // OpenRocket greys the view row by the snapshot's material at the view row's index.
        const bool openRocketGrey = !table.rows.at(view).material.userDefined;
        const bool wrong = std::ranges::find(sort.wrongColour, view) != sort.wrongColour.end();
        if (model.isDimmed(row) != !model.material(row).isUserDefined() ||
            (model.isDimmed(row) != openRocketGrey) != wrong)
        {
            mismatches.push_back("row " + std::to_string(row));
        }
    }
    return mismatches;
}

/// Expects the page's table after the header clicks of @p sort of @p table, from no sort keys,
/// to have the pins' sort keys and order, every row dimmed by its own material.
void expectTableSort(const MaterialEditPanel& page, const MaterialTablePin& table,
                     const QtRocket::Test::MaterialSortPin& sort)
{
    MaterialTableModel& model = page.model();
    model.setSortKeys({});
    for (const std::size_t column : sort.clicks)
    {
        Q_EMIT page.table().horizontalHeader()->sectionClicked(static_cast<int>(column));
    }
    EXPECT_EQ(sortKeyPins(model), sort.keys);
    EXPECT_EQ(rowOrder(model), sort.order);
    EXPECT_EQ(dimmingMismatches(model, table, sort), std::vector<std::string>());
}

/// Expects the page's table after each of the pins' @p table's header-click sequences to have
/// the pins' sort keys and order, every row dimmed by its own material, unlike OpenRocket's rows
/// of the wrong colour (OpenRocket bug 77).
void expectTableSorts(const MaterialEditPanel& page, const MaterialTablePin& table)
{
    ASSERT_FALSE(table.sorts.empty());
    for (const auto& sort : table.sorts)
    {
        expectTableSort(page, table, sort);
    }
    page.model().setSortKeys({});
}

/// The table pins' @p id against the page.
void expectTable(std::string_view id)
{
    const MaterialTablePin* const table = pinnedTable(id);
    ASSERT_NE(table, nullptr);
    PageWorld                world;
    const MaterialEditPanel& page = tablePage(world, *table);
    expectTableRows(page, *table);
    expectTableButtons(page, *table);
    expectTableSorts(page, *table);
}

TEST_F(MaterialEditPanelGolden, TheTableOfANewDesignAsOpenRocket)
{
    expectTable("new");
}

TEST_F(MaterialEditPanelGolden, TheTableWithUserAndDocumentMaterialsAsOpenRocket)
{
    expectTable("document-materials");
}

// ------------------------------------------------------------------------------ the walk

/// "select row <row> (<name>) | New=... Edit=... Delete=... Revert all=..." of the page with the
/// row @p row selected, as the probe's step lines.
[[nodiscard]] std::string selectStep(const MaterialEditPanel& page, int row)
{
    page.table().selectRow(row);
    const auto state = [](const QPushButton& button) {
        return std::string(button.isEnabled() ? "enabled" : "disabled");
    };
    return "select row " + std::to_string(row) + " (" + page.model().material(row).getName() +
           ") | New=" + state(page.addButton()) + " Edit=" + state(page.editButton()) +
           " Delete=" + state(page.deleteButton()) + " Revert all=" + state(page.revertButton());
}

TEST_F(MaterialEditPanelGolden, ThePagesWalkAsOpenRocket)
{
    // PreferencesProbe's walk of the Materials page of a new design, every line shown.
    namespace Pins = Gui::Test::PreferencesPagePins;
    EXPECT_EQ(std::ranges::count(Pins::kMaterialsPageWalkMarks, std::string_view()),
              static_cast<std::ptrdiff_t>(Pins::kMaterialsPageWalkMarks.size()));
    PageWorld world;
    world.addNewDesign("A");
    const MaterialEditPanel& page = world.makePage("A");
    EXPECT_EQ(Gui::Test::materialsPageWalk(page), Gui::Test::qtRocketMaterialsPageWalk());
    EXPECT_EQ(
        Gui::Test::qtRocketMaterialsPageWalk(),
        std::vector<std::string>(Pins::kMaterialsPageWalk.begin(), Pins::kMaterialsPageWalk.end()));
    EXPECT_EQ(selectStep(page, 0), Pins::kMaterialsPageSteps.at(0));
    EXPECT_EQ(selectStep(page, 40), Pins::kMaterialsPageSteps.at(1));
    EXPECT_EQ(selectStep(page, 81), Pins::kMaterialsPageSteps.at(2));
}

// ------------------------------------------------------------------------------ New

TEST_F(MaterialEditPanelGolden, NewOfAnApplicationMaterial)
{
    // Bug 85: OpenRocket marks the saved design modified; it stays saved here.
    runScenario("new-application-material", newDesignA);
}

TEST_F(MaterialEditPanelGolden, NewOfADocumentLineMaterial)
{
    runScenario("new-document-material", newDesignA);
}

TEST_F(MaterialEditPanelGolden, NewOfAMaterialEqualToABuiltinOne)
{
    // Bug 75: the application's Balsa stays an application material; the design gets a copy.
    runScenario("new-equal-to-builtin", newDesignA);
}

TEST_F(MaterialEditPanelGolden, NewWithAShearModulusOfZero)
{
    // Bug 79: the shear modulus stays 0 (OpenRocket's field makes it 1 Pa).
    runScenario("new-shear-zero", newDesignA);
}

// ------------------------------------------------------------------------------ Edit

TEST_F(MaterialEditPanelGolden, EditOfADocumentMaterialReachesTheUndoHistory)
{
    // The edit reaches the components and the states of the undo history: an undo of the step
    // before it keeps the new density.
    runScenario("edit-document-material", [](PageWorld& world) {
        sharedDocumentMaterialDesign(world);
        OpenRocketDocument& design = world.design("A");
        design.addUndoPosition("Change nose length");
        noseOf(design).setLength(0.2);
    });
}

TEST_F(MaterialEditPanelGolden, EditOfADocumentMaterialOfADesignOpenedFromAFile)
{
    // Bug 73: OpenRocket changes one of the two components (an instance each); QtRocket both.
    runScenario("edit-document-material-reloaded", [](PageWorld& world) {
        PageWorld built;
        sharedDocumentMaterialDesign(built);
        world.addReloadedDesign("A", built.design("A"), "shared-document-material.ork");
    });
}

TEST_F(MaterialEditPanelGolden, EditOfADocumentMaterialIntoTheApplication)
{
    runScenario("edit-document-material-add", [](PageWorld& world) {
        OpenRocketDocument& design = world.addNewDesign("A");
        tubeOf(design).setMaterial(
            probeMaterial(Material::Type::BULK, "DocMat10", 555, 0, MaterialGroup::CUSTOM, true));
    });
}

TEST_F(MaterialEditPanelGolden, EditOfAnApplicationMaterialTwoDesignsUse)
{
    runScenario("edit-application-material", [](PageWorld& world) {
        sharedApplicationMaterialDesigns(world, probeMaterial(Material::Type::BULK, "SharedUser",
                                                              720, 0, MaterialGroup::WOODS, false));
    });
}

/// edit-builtin-*'s design: its tube of the application's Aluminum.
void aluminumTubeDesign(PageWorld& world)
{
    OpenRocketDocument& design = world.addNewDesign("A");
    tubeOf(design).setMaterial(
        applicationMaterial(world.application(), Material::Type::BULK, "Aluminum"));
}

TEST_F(MaterialEditPanelGolden, EditOfABuiltinMaterialUnchanged)
{
    // Bugs 74 and 85: nothing changes, and the design stays saved.
    runScenario("edit-builtin-unchanged", aluminumTubeDesign);
}

TEST_F(MaterialEditPanelGolden, EditOfABuiltinMaterialChanged)
{
    // Bugs 74 and 85: the built-in stays beside the new user material.
    runScenario("edit-builtin-changed", aluminumTubeDesign);
}

// ------------------------------------------------------------------------------ Delete

TEST_F(MaterialEditPanelGolden, DeleteOfUnusedMaterials)
{
    runScenario("delete-unused", [](PageWorld& world) {
        OpenRocketDocument& design = world.addNewDesign("A");
        world.application().addMaterial(probeMaterial(Material::Type::SURFACE, "UnusedUser", 0.07,
                                                      0, MaterialGroup::FABRICS, false));
        design.getDocumentMaterials().addMaterial(
            probeMaterial(Material::Type::BULK, "UnusedDoc", 800, 0, MaterialGroup::CUSTOM, true));
    });
}

TEST_F(MaterialEditPanelGolden, DeleteOfAnUnusedApplicationMaterial)
{
    // Bug 85: the saved design stays saved.
    runScenario("delete-application-unused", [](PageWorld& world) {
        world.addNewDesign("A");
        world.application().addMaterial(
            probeMaterial(Material::Type::BULK, "UnusedApp", 720, 0, MaterialGroup::WOODS, false));
    });
}

/// delete-document-material-in-use's design: its tube "Tube <A&B>" of the document material
/// Doc1Mat, saved to a file and opened again.
void documentMaterialInUseDesign(PageWorld& world)
{
    PageWorld           built;
    OpenRocketDocument& design = built.addNewDesign("A");
    tubeOf(design).setName("Tube <A&B>");
    tubeOf(design).setMaterial(
        probeMaterial(Material::Type::BULK, "Doc1Mat", 640, 0, MaterialGroup::CUSTOM, true));
    world.addReloadedDesign("A", design, "in-use.ork");
}

TEST_F(MaterialEditPanelGolden, DeleteOfADocumentMaterialInUse)
{
    // Bug 84: the message escapes the tube's name "Tube <A&B>". Bug 85: the design, which nothing
    // changes, stays saved with nothing to undo (the pins' QtRocket state, regenerated in
    // Milestone 5's run 3: OpenRocket's MASS_CHANGE makes it modified and undoable).
    runScenario("delete-document-material-in-use", documentMaterialInUseDesign);
}

TEST_F(MaterialEditPanelGolden, DeleteOfAnApplicationMaterialTwoDesignsUse)
{
    // Bug 76: both designs keep it as a document material (OpenRocket: the page's design only).
    runScenario("delete-application-material-in-use", [](PageWorld& world) {
        sharedApplicationMaterialDesigns(world, probeMaterial(Material::Type::BULK, "SharedUser2",
                                                              725, 0, MaterialGroup::WOODS, false));
    });
}

TEST_F(MaterialEditPanelGolden, DeleteOfAnApplicationMaterialOnlyAFilletUses)
{
    // Bug 80: the fillet's material is in use: the warning, and the design keeps it.
    runScenario("delete-application-material-fillet", [](PageWorld& world) {
        OpenRocketDocument& design = world.addNewDesign("A");
        TrapezoidFinSet&    fins   = tubeOf(design).addChild(std::make_unique<TrapezoidFinSet>());
        const Material      fillet = probeMaterial(Material::Type::BULK, "FilletUser", 1100, 0,
                                                   MaterialGroup::PLASTICS, false);
        world.application().addMaterial(fillet);
        fins.setFilletMaterial(fillet);
    });
}

// ------------------------------------------------------------------------------ Revert all

TEST_F(MaterialEditPanelGolden, RevertAllAnsweredNo)
{
    runScenario("revert-all-no", revertAllDesign);
}

TEST_F(MaterialEditPanelGolden, RevertAllKeepsTheMaterialsInUse)
{
    // Bug 81: the materials the design uses stay, the application's as document materials.
    runScenario("revert-all", revertAllDesign);
}

TEST_F(MaterialEditPanelGolden, RevertAllOfApplicationMaterialsOnly)
{
    // Bug 85: the saved design stays saved.
    runScenario("revert-all-application-only", [](PageWorld& world) {
        world.addNewDesign("A");
        world.application().addMaterial(probeMaterial(Material::Type::SURFACE, "UnusedApp7", 0.05,
                                                      0, MaterialGroup::FABRICS, false));
    });
}

// ------------------------------------------------------------------------------ the refresh

/// Expects @p page's sort keys, order and selection to be the pins' sortAfter of @p scenario.
void expectSortAfter(const MaterialEditPanel& page, const MaterialScenarioPin& scenario)
{
    ASSERT_TRUE(scenario.sortAfter.has_value());
    const QtRocket::Test::MaterialSortAfterPin sortAfter =
        scenario.sortAfter.value_or(QtRocket::Test::MaterialSortAfterPin());
    EXPECT_EQ(sortKeyPins(page.model()), sortAfter.keys);
    EXPECT_EQ(rowOrder(page.model()), sortAfter.order);
    EXPECT_EQ(page.selectedRow(), sortAfter.selectedRow);
}

/// The table sorted by Material, descending (two header clicks), and its sixth row selected.
void sortByNameDescendingAndSelectARow(const MaterialEditPanel& page)
{
    Q_EMIT page.table().horizontalHeader()->sectionClicked(MaterialTableModel::kMaterialColumn);
    Q_EMIT page.table().horizontalHeader()->sectionClicked(MaterialTableModel::kMaterialColumn);
    page.table().selectRow(5);
}

TEST_F(MaterialEditPanelGolden, TheRefreshAfterNewKeepsTheSortKeysAndClearsTheSelection)
{
    runScenario("refresh-keeps-sort-keys", newDesignA,
                {.beforeSteps = sortByNameDescendingAndSelectARow, .afterSteps = expectSortAfter});
}

// ------------------------------------------------------------------------------ the preferences
// dialog

/// The design A of the scenarios preferences-* and the application's user material @p name of
/// the density @p density, Bulk of the group Custom (MaterialsProbe.preferencesCancel(),
/// preferencesReset(): its newDesign() in a frame, then Databases.addMaterial()).
void preferencesDesign(PageWorld& world, std::string name, double density)
{
    world.addNewDesign("A");
    world.application().addMaterial(probeMaterial(Material::Type::BULK, std::move(name), density, 0,
                                                  MaterialGroup::CUSTOM, false));
}

/// The questions the dialog's buttons ask in the last step of the scenario @p scenario, as
/// promptLines() writes them: the expected differences from the pins' step, which shows none. The
/// probe took that step without the button: MaterialsProbe.preferencesCancel() imports the
/// dialog's snapshot, as PreferencesDialog's Cancel does once its question is answered Yes, and
/// preferencesReset() calls SwingPreferences.clearPreferences(), as the General page's "Reset all
/// preferences" does once its question is answered Yes. OpenRocket's buttons ask them as
/// QtRocket's do (PreferencesDialog.java:123-139; GeneralPreferencesPanel.java:444-461, whose
/// message QtRocket shows with its own name).
[[nodiscard]] std::vector<std::string> unpinnedQuestionLines(std::string_view scenario)
{
    if (scenario == "preferences-cancel")
    {
        // Discard Preference Changes (UserPrompts::askDiscardChanges(PREFERENCE_CHANGES)).
        return {"discard question", "title ", "text PREFERENCE_CHANGES"};
    }
    EXPECT_EQ(scenario, "preferences-reset");
    return {"question Yes|No",
            "title Reset preferences?",
            "text WARNING",
            "text Are you sure you want to reset all your preferences?",
            "message OK",
            "title Reload QtRocket",
            "text WARNING",
            "text You may need to restart QtRocket for some of the changes to take effect."};
}

/// The questions and messages @p world's prompts were asked after their first @p prompted ones,
/// as promptLines() writes them.
[[nodiscard]] std::vector<std::string> promptLinesSince(PageWorld& world, std::size_t prompted)
{
    std::vector<std::string> lines;
    for (std::size_t index = prompted; index < world.prompts().prompts().size(); ++index)
    {
        std::ranges::copy(promptLines(world.prompts().prompts()[index]), std::back_inserter(lines));
    }
    return lines;
}

/// The step "Cancel" of @p scenario through @p world's dialog as a user takes it: its Cancel
/// button, the question answered Discard; the dialog closes.
void cancelThroughTheDialog(PageWorld& world, const MaterialScenarioPin& scenario,
                            const MaterialStepPin& step)
{
    SCOPED_TRACE(step.action + " " + step.target.value_or(""));
    EXPECT_EQ(step.action, "Cancel");
    EXPECT_EQ(step.target, std::optional<std::string>("the preferences dialog"));
    EXPECT_TRUE(step.dialogs.empty());
    const std::size_t prompted = world.prompts().prompts().size();
    world.prompts().answerDiscardChanges({.discard = true, .doNotAskAgain = false});
    world.dialog().cancelButton()->click();
    EXPECT_TRUE(world.dialog().isClosed());
    EXPECT_EQ(promptLinesSince(world, prompted), unpinnedQuestionLines(scenario.id));
}

/// The step "Reset all preferences" of @p scenario through @p world's dialog as a user takes it:
/// the General tab, its "Reset all preferences", the question answered Yes; the dialog shows its
/// new pages on the General tab.
void resetThroughTheDialog(PageWorld& world, const MaterialScenarioPin& scenario,
                           const MaterialStepPin& step)
{
    SCOPED_TRACE(step.action);
    EXPECT_EQ(step.action, "Reset all preferences");
    EXPECT_TRUE(step.dialogs.empty());
    const PreferencesDialog& dialog = world.dialog();
    dialog.tabs()->setCurrentWidget(dialog.generalPage());
    const std::size_t prompted = world.prompts().prompts().size();
    world.prompts().answerYesNo(true);
    dialog.generalPage()->resetAllPreferencesButton()->click();
    EXPECT_FALSE(dialog.isClosed());
    EXPECT_EQ(dialog.tabs()->currentWidget(), dialog.generalPage());
    EXPECT_EQ(promptLinesSince(world, prompted), unpinnedQuestionLines(scenario.id));
}

TEST_F(MaterialEditPanelGolden, ThePreferencesDialogsCancelKeepsTheMaterialsAsThePageLeftThem)
{
    // Bug 82: the dialog's page deletes the application's user material Before and adds During;
    // Cancel restores the other preferences and keeps the store's userMaterials node as it is
    // (OpenRocket's import of its snapshot stores Before again and drops During).
    const MaterialScenarioPin* const scenario = pinnedScenario("preferences-cancel");
    ASSERT_NE(scenario, nullptr);
    EXPECT_EQ(scenario->bugs, std::vector<int>{82});
    ASSERT_EQ(scenario->steps.size(), 3U);
    ASSERT_TRUE(scenario->beforeCancel.has_value());
    PageWorld world;
    preferencesDesign(world, "Before", 100);
    giveSavedStates(world, scenario->before);
    expectState(world, nullptr, scenario->before, "before");
    world.makeDialog("A");
    takeStep(world, *scenario, scenario->steps.at(0));
    takeStep(world, *scenario, scenario->steps.at(1));
    expectState(world, nullptr, scenario->beforeCancel.value_or(MaterialsStatePin()),
                "before the Cancel");
    cancelThroughTheDialog(world, *scenario, scenario->steps.at(2));
    expectState(world, nullptr, scenario->expected(), "QtRocket");
}

TEST_F(MaterialEditPanelGolden, ThePreferencesDialogsResetAllPreferencesTakesTheUserMaterialsOut)
{
    // Bug 83: the reset takes the application's user material ResetUser out of the application
    // too, and the dialog's new Materials page lists it no longer (OpenRocket lists it until the
    // next start).
    const MaterialScenarioPin* const scenario = pinnedScenario("preferences-reset");
    ASSERT_NE(scenario, nullptr);
    EXPECT_EQ(scenario->bugs, std::vector<int>{83});
    ASSERT_EQ(scenario->steps.size(), 1U);
    PageWorld world;
    preferencesDesign(world, "ResetUser", 150);
    giveSavedStates(world, scenario->before);
    world.makeDialog("A");
    expectState(world, &world.page(), scenario->before, "before");
    resetThroughTheDialog(world, *scenario, scenario->steps.front());
    expectState(world, &world.page(), scenario->expected(), "QtRocket");
}

}  // namespace

}  // namespace QtRocket::Gui

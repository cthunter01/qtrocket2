// The Materials page of the preferences dialog (MaterialEditPanel: OpenRocket's
// MaterialEditPanel, swing gui/dialogs/preferences/MaterialEditPanel.java), with the ports of
// OpenRocket's MaterialEditPanelTest. The page against OpenRocket's own (its tables, walk and
// scenarios, with QtRocket's fixes of bugs 73-85) is material_edit_panel_golden_tests.cpp's.

#include "QtRocket/gui/dialogs/MaterialEditPanel.h"

#include <array>
#include <cstddef>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <QAbstractItemView>
#include <QCoreApplication>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QModelIndex>
#include <QPushButton>
#include <QString>
#include <QStringList>
#include <QTableView>
#include <QWidget>
#include <Qt>
#include <QtContainerFwd>

#include <gtest/gtest.h>

#include "ForwardingUserPrompts.h"
#include "GuiTestSupport.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/gui/dialogs/MaterialTableModel.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/StyledLabel.h"
#include "QtRocket/material/BuiltinMaterials.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/material/MaterialGroup.h"
#include "QtRocket/material/MaterialStorage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/NoseCone.h"
#include "ScriptedUserPrompts.h"
#include "goldens/MaterialsPinChecks.h"

namespace QtRocket::Gui
{

namespace
{

using MaterialEditPanelTest = Gui::Test::GuiTest;
using Gui::Test::ScriptedUserPrompts;
using Answer  = UserPrompts::CustomMaterialAnswer;
using Request = UserPrompts::CustomMaterialRequest;

/// A user-defined material of the given fields, a document material when @p document.
[[nodiscard]] Material userMaterial(Material::Type type, std::string name, double density,
                                    MaterialGroup group, bool document)
{
    return Material::newMaterial(type, std::move(name), density, 0, group, true, document);
}

/// A page's surroundings: the application's built-in materials, the scripted prompts and the
/// designs (a new design A with "Nose" and "Tube", saved, and any others), all open.
struct PageHost
{
    MaterialStorage                                  application;
    ScriptedUserPrompts                              prompts;
    QtRocket::Test::MaterialsScenarioDesign          design{false};
    std::vector<std::unique_ptr<OpenRocketDocument>> others;
    std::unique_ptr<MaterialEditPanel>               page;

    PageHost() { addBuiltinMaterials(application); }

    /// The open designs: A, then the others.
    [[nodiscard]] std::vector<OpenRocketDocument*> openDocuments() const
    {
        std::vector<OpenRocketDocument*> documents{design.document.get()};
        for (const auto& other : others)
        {
            documents.push_back(other.get());
        }
        return documents;
    }

    /// Makes the page of A over the open designs, asking through @p asking (the scripted prompts
    /// by default).
    MaterialEditPanel& makePage(UserPrompts* asking = nullptr)
    {
        page = std::make_unique<MaterialEditPanel>(
            *design.document, application, asking == nullptr ? prompts : *asking,
            [this] { return openDocuments(); }, nullptr);
        return *page;
    }

    /// A second design, its tube of @p material.
    OpenRocketDocument& addOtherDesign(const Material& material)
    {
        QtRocket::Test::MaterialsScenarioDesign other(false);
        other.tube->setMaterial(material);
        others.push_back(std::move(other.document));
        return *others.back();
    }
};

/// The first row of the material named @p name in @p page (with @p documentOnly, of the design's
/// material of that name), -1 for none.
[[nodiscard]] int rowNamed(const MaterialEditPanel& page, const std::string& name,
                           bool documentOnly = false)
{
    for (int row = 0; row < page.model().rowCount(); ++row)
    {
        const Material& material = page.model().material(row);
        if (material.getName() == name && (!documentOnly || material.isDocumentMaterial()))
        {
            return row;
        }
    }
    return -1;
}

/// Selects the row of the material named @p name alone (with @p documentOnly, the design's).
void selectNamed(const MaterialEditPanel& page, const std::string& name, bool documentOnly = false)
{
    const int row = rowNamed(page, name, documentOnly);
    ASSERT_GE(row, 0) << name;
    page.table().selectRow(row);
}

/// Adds the row of the material named @p name to the selection.
void addToSelection(const MaterialEditPanel& page, const std::string& name)
{
    const int row = rowNamed(page, name);
    ASSERT_GE(row, 0) << name;
    page.table().selectionModel()->select(page.model().index(row, 0),
                                          QItemSelectionModel::Select | QItemSelectionModel::Rows);
}

/// The enabled states of New, Edit, Delete and Revert all, in that order.
[[nodiscard]] std::array<bool, 4> buttonStates(const MaterialEditPanel& page)
{
    return {page.addButton().isEnabled(), page.editButton().isEnabled(),
            page.deleteButton().isEnabled(), page.revertButton().isEnabled()};
}

/// The custom material dialog's answer of @p material's fields, Add ticked as @p add.
[[nodiscard]] Answer answerOf(const Material& material, bool add)
{
    return {.type                = material.getType(),
            .name                = QtStrings::fromUtf8(material.getName()),
            .density             = material.getDensity(),
            .inPlaneShearModulus = material.getInPlaneShearModulus(),
            .group               = material.getGroup(),
            .addToDatabase       = add};
}

/// @p property of New, Edit, Delete and Revert all, in that order.
[[nodiscard]] QStringList buttonProperties(const MaterialEditPanel& page,
                                           QString (QPushButton::*property)() const)
{
    QStringList properties;
    for (const QPushButton* const button :
         {&page.addButton(), &page.editButton(), &page.deleteButton(), &page.revertButton()})
    {
        properties.append((button->*property)());
    }
    return properties;
}

TEST_F(MaterialEditPanelTest, TheWidgetsAreOpenRocketsOnes)
{
    PageHost                 host;
    const MaterialEditPanel& page = host.makePage();
    EXPECT_EQ(page.objectName(), QStringLiteral("materialEditPanel"));
    EXPECT_EQ(page.table().objectName(), QStringLiteral("table"));
    EXPECT_EQ(page.table().model(), &page.model());
    // JTable's MULTIPLE_INTERVAL_SELECTION of whole rows, no row header, no editing, its sorter
    // the model's.
    EXPECT_EQ(page.table().selectionMode(), QAbstractItemView::ExtendedSelection);
    EXPECT_EQ(page.table().selectionBehavior(), QAbstractItemView::SelectRows);
    EXPECT_EQ(page.table().editTriggers(), QAbstractItemView::NoEditTriggers);
    EXPECT_FALSE(page.table().isSortingEnabled());
    EXPECT_TRUE(page.table().verticalHeader()->isHidden());
    EXPECT_TRUE(page.table().horizontalHeader()->isSortIndicatorShown());

    const QStringList names = buttonProperties(page, &QPushButton::objectName);
    const QStringList texts = buttonProperties(page, &QPushButton::text);
    const QStringList tips  = buttonProperties(page, &QPushButton::toolTip);
    EXPECT_EQ(names, (QStringList{QStringLiteral("addButton"), QStringLiteral("editButton"),
                                  QStringLiteral("deleteButton"), QStringLiteral("revertButton")}));
    EXPECT_EQ(texts, (QStringList{QStringLiteral("New"), QStringLiteral("Edit"),
                                  QStringLiteral("Delete"), QStringLiteral("Revert all")}));
    EXPECT_EQ(tips, (QStringList{QStringLiteral("Add a new material"),
                                 QStringLiteral("Edit an existing material"),
                                 QStringLiteral("Delete a user-defined material"),
                                 QStringLiteral("Delete all user-defined materials")}));
    EXPECT_GE(page.revertButton().minimumWidth(), MaterialEditPanel::kRevertAllWidth);
    EXPECT_EQ(page.noteLabel().text(),
              QStringLiteral("<html>Editing application materials will not affect existing rocket "
                             "designs. <br>Editing document materials <b>does</b> affect the "
                             "rocket design using the material.</html>"));
}

TEST_F(MaterialEditPanelTest, TheButtonsFollowTheLowestSelectedRow)
{
    // setButtonStates(): New always, Edit with a selection, Delete for a user-defined material of
    // the lowest selected row, Revert all with any user-defined material.
    PageHost                 host;
    const MaterialEditPanel& page = host.makePage();
    EXPECT_EQ(buttonStates(page), (std::array{true, false, false, false}));
    selectNamed(page, "Aluminum");
    EXPECT_EQ(buttonStates(page), (std::array{true, true, false, false}));

    PageHost user;
    user.application.addMaterial(
        userMaterial(Material::Type::BULK, "Zeta user", 2650, MaterialGroup::METALS, false));
    const MaterialEditPanel& userPage = user.makePage();
    EXPECT_EQ(buttonStates(userPage), (std::array{true, false, false, true}));
    selectNamed(userPage, "Zeta user");
    EXPECT_EQ(buttonStates(userPage), (std::array{true, true, true, true}));
    // With a built-in row above it selected too, the built-in one acts.
    addToSelection(userPage, "Aluminum");
    EXPECT_EQ(userPage.model().material(userPage.selectedRow()).getName(), "Aluminum");
    EXPECT_EQ(buttonStates(userPage), (std::array{true, true, false, true}));
    // Sorted by name descending, the user material is the lowest selected row.
    userPage.model().toggleSortOrder(MaterialTableModel::kMaterialColumn);
    userPage.model().toggleSortOrder(MaterialTableModel::kMaterialColumn);
    EXPECT_EQ(userPage.model().material(userPage.selectedRow()).getName(), "Zeta user");
    EXPECT_EQ(buttonStates(userPage), (std::array{true, true, true, true}));

    // A document material counts for Revert all.
    PageHost document;
    document.design.document->getDocumentMaterials().addMaterial(
        userMaterial(Material::Type::LINE, "Doc line", 0.001, MaterialGroup::CUSTOM, true));
    EXPECT_EQ(buttonStates(document.makePage()), (std::array{true, false, false, true}));
}

TEST_F(MaterialEditPanelTest, MaterialTableIncludesAllDatabaseMaterials)
{
    // Port of MaterialEditPanelTest.materialTableIncludesAllDatabaseMaterials: the table holds
    // every application and document material of each type.
    PageHost            host;
    OpenRocketDocument& document  = *host.design.document;
    MaterialStorage&    materials = document.getDocumentMaterials();
    materials.addMaterial(Material::newMaterial(Material::Type::BULK, "Document bulk material",
                                                1000, MaterialGroup::CUSTOM, true, true));
    materials.addMaterial(Material::newMaterial(Material::Type::SURFACE,
                                                "Document surface material", 0.1,
                                                MaterialGroup::CUSTOM, true, true));
    materials.addMaterial(Material::newMaterial(Material::Type::LINE, "Document line material",
                                                0.001, MaterialGroup::CUSTOM, true, true));
    const MaterialEditPanel& page  = host.makePage();
    const auto*              table = page.findChild<QTableView*>();
    ASSERT_NE(table, nullptr);
    const std::size_t applicationMaterialCount = host.application.bulkMaterials().size() +
                                                 host.application.surfaceMaterials().size() +
                                                 host.application.lineMaterials().size();
    const std::size_t documentMaterialCount    = materials.totalMaterialCount();
    EXPECT_EQ(applicationMaterialCount + documentMaterialCount,
              static_cast<std::size_t>(table->model()->rowCount()));
}

TEST_F(MaterialEditPanelTest, MaterialRowsRemainReadableWhileDatabaseChanges)
{
    // Port of MaterialEditPanelTest.materialRowsRemainReadableWhileDatabaseChanges: a material
    // removed from its database (the remove phase of an edit) stays a readable row until the page
    // refreshes the table.
    PageHost       host;
    const Material material = Material::newMaterial(Material::Type::LINE, "Issue 3166 material",
                                                    0.001, MaterialGroup::CUSTOM, true, true);
    host.design.document->getDocumentMaterials().addMaterial(material);
    const MaterialEditPanel& page  = host.makePage();
    MaterialTableModel&      model = page.model();

    model.toggleSortOrder(0);
    const std::size_t materialModelRow = model.snapshot().size() - 1;
    EXPECT_EQ(model.snapshot().at(materialModelRow).getName(), material.getName());
    const int materialViewRow = model.rowOfSnapshot(materialModelRow);

    // Simulate the remove phase of editing the material before the table change is announced.
    ASSERT_TRUE(host.design.document->getDocumentMaterials().removeMaterial(material));

    EXPECT_EQ(materialModelRow + 1, static_cast<std::size_t>(model.rowCount()));
    EXPECT_EQ(model.snapshot().size(), materialModelRow + 1);
    const QString displayed =
        model.data(model.index(materialViewRow, 0), Qt::DisplayRole).toString();
    EXPECT_EQ(displayed, QtStrings::fromUtf8(material.getName()));
}

TEST_F(MaterialEditPanelTest, NewAddsTheDialogsMaterialAndRefreshesTheTable)
{
    PageHost                 host;
    const MaterialEditPanel& page = host.makePage();
    selectNamed(page, "Aluminum");
    page.model().toggleSortOrder(MaterialTableModel::kMaterialColumn);
    const Material made =
        userMaterial(Material::Type::BULK, "New user", 700, MaterialGroup::WOODS, false);
    host.prompts.answerCustomMaterial(answerOf(made, true));
    page.addButton().click();
    ASSERT_EQ(host.prompts.customMaterialRequests().size(), 1U);
    EXPECT_EQ(host.prompts.customMaterialRequests().front(),
              (Request{.title         = QStringLiteral("Add a custom material"),
                       .note          = QString(),
                       .material      = std::nullopt,
                       .copyTypeOnly  = false,
                       .addToDatabase = true}));
    EXPECT_TRUE(host.application.bulkMaterials().contains(made));
    // The refresh shows it, keeps the sort keys and clears the selection.
    EXPECT_GE(rowNamed(page, "New user"), 0);
    EXPECT_EQ(page.model().sortKeys().keys().size(), 1U);
    EXPECT_EQ(page.selectedRow(), -1);
    EXPECT_TRUE(page.revertButton().isEnabled());
    // OpenRocket bug 85: an application material alone leaves the design saved.
    EXPECT_TRUE(host.design.document->isSaved());
}

TEST_F(MaterialEditPanelTest, CancelChangesNothing)
{
    PageHost                 host;
    const MaterialEditPanel& page = host.makePage();
    selectNamed(page, "Aluminum");
    host.prompts.answerCustomMaterial(std::nullopt);
    page.editButton().click();
    host.prompts.answerCustomMaterial(std::nullopt);
    page.addButton().click();
    EXPECT_EQ(host.prompts.customMaterialRequests().size(), 2U);
    // Java returns before its fireChange(): the selection stays, nothing is added.
    EXPECT_EQ(page.model().material(page.selectedRow()).getName(), "Aluminum");
    EXPECT_TRUE(QtRocket::Test::applicationMaterialLines(host.application).empty());
    EXPECT_TRUE(host.design.document->isSaved());
}

TEST_F(MaterialEditPanelTest, EditAsksAboutTheLowestSelectedRowsMaterial)
{
    PageHost       host;
    const Material document =
        userMaterial(Material::Type::BULK, "Doc material", 400, MaterialGroup::CUSTOM, true);
    host.design.document->getDocumentMaterials().addMaterial(document);
    const MaterialEditPanel& page = host.makePage();
    // The design's bulk materials follow the application's: Aluminum's row is above.
    selectNamed(page, "Doc material");
    addToSelection(page, "Aluminum");
    ASSERT_LT(rowNamed(page, "Aluminum"), rowNamed(page, "Doc material"));
    host.prompts.answerCustomMaterial(std::nullopt);
    page.editButton().click();
    // A built-in material: "Add a custom material" with the note, Add ticked.
    selectNamed(page, "Doc material");
    host.prompts.answerCustomMaterial(std::nullopt);
    page.editButton().click();
    ASSERT_EQ(host.prompts.customMaterialRequests().size(), 2U);
    const Request& builtin = host.prompts.customMaterialRequests().front();
    EXPECT_EQ(builtin.material.value_or(document).getName(), "Aluminum");
    EXPECT_EQ(builtin.title, QStringLiteral("Add a custom material"));
    EXPECT_EQ(builtin.note, QStringLiteral("The built-in materials cannot be modified."));
    EXPECT_EQ(builtin.addToDatabase, std::optional(true));
    // A document material: "Edit material", Add not ticked.
    EXPECT_EQ(host.prompts.customMaterialRequests().back(),
              (Request{.title         = QStringLiteral("Edit material"),
                       .note          = QString(),
                       .material      = document,
                       .copyTypeOnly  = false,
                       .addToDatabase = false}));
}

TEST_F(MaterialEditPanelTest, EditOfADocumentMaterialReachesEveryComponentAndUnchangedNothing)
{
    // OpenRocket bug 73: every component of an equal material. OpenRocket bug 85: an unchanged
    // material leaves the design saved.
    PageHost       host;
    const Material shared =
        userMaterial(Material::Type::BULK, "Shared doc", 500, MaterialGroup::CUSTOM, true);
    host.design.nose->setMaterial(shared);
    host.design.tube->setMaterial(shared);
    host.design.document->setSaved(true);
    const MaterialEditPanel& page = host.makePage();
    selectNamed(page, "Shared doc");
    host.prompts.answerCustomMaterial(answerOf(shared, false));
    page.editButton().click();
    EXPECT_TRUE(host.design.document->isSaved());
    EXPECT_EQ(host.design.tube->getMaterial().getDensity(), 500.0);

    selectNamed(page, "Shared doc");
    Answer denser  = answerOf(shared, false);
    denser.density = 600;
    host.prompts.answerCustomMaterial(denser);
    page.editButton().click();
    EXPECT_EQ(host.design.nose->getMaterial().getDensity(), 600.0);
    EXPECT_EQ(host.design.tube->getMaterial().getDensity(), 600.0);
    EXPECT_EQ(QtRocket::Test::documentMaterialLines(*host.design.document),
              (std::vector<std::string>{"BULK|Shared doc|600.0|0.0|Custom user-defined document"}));
    EXPECT_FALSE(host.design.document->isSaved());
}

TEST_F(MaterialEditPanelTest, ADoubleClickClicksEditInTheNextTurnOfTheEventLoop)
{
    PageHost                 host;
    const MaterialEditPanel& page = host.makePage();
    const int                row  = rowNamed(page, "Balsa");
    page.table().selectRow(row);
    host.prompts.answerCustomMaterial(std::nullopt);
    Q_EMIT page.table().doubleClicked(page.model().index(row, 0));
    EXPECT_TRUE(host.prompts.customMaterialRequests().empty());
    QCoreApplication::processEvents();
    ASSERT_EQ(host.prompts.customMaterialRequests().size(), 1U);
    EXPECT_EQ(host.prompts.customMaterialRequests()
                  .front()
                  .material.value_or(Material::newMaterial(Material::Type::BULK, "None", 1, true))
                  .getName(),
              "Balsa");
}

/// Prompts that destroy the page while its custom material dialog or its message is open (the
/// window closed meanwhile), then answer from the script.
class ClosingPagePrompts final : public Gui::Test::ForwardingUserPrompts
{
public:
    ClosingPagePrompts(UserPrompts& delegate, std::unique_ptr<MaterialEditPanel>& page)
      : ForwardingUserPrompts(delegate), m_page(&page)
    {
    }

    [[nodiscard]] std::optional<CustomMaterialAnswer> askCustomMaterial(
        QWidget* parent, const CustomMaterialRequest& request) override
    {
        m_page->reset();
        return ForwardingUserPrompts::askCustomMaterial(parent, request);
    }

    void showMessage(QWidget* parent, const Message& message) override
    {
        m_page->reset();
        ForwardingUserPrompts::showMessage(parent, message);
    }

private:
    std::unique_ptr<MaterialEditPanel>* m_page;
};

TEST_F(MaterialEditPanelTest, APageGoneDuringItsDialogOrMessageChangesNothing)
{
    PageHost       host;
    const Material used =
        userMaterial(Material::Type::BULK, "Used user", 610, MaterialGroup::WOODS, false);
    host.application.addMaterial(used);
    host.design.tube->setMaterial(used);
    host.design.document->setSaved(true);
    ClosingPagePrompts closing(host.prompts, host.page);

    host.makePage(&closing);
    host.prompts.answerCustomMaterial(answerOf(
        userMaterial(Material::Type::BULK, "Never", 1, MaterialGroup::CUSTOM, false), true));
    host.page->addButton().click();
    EXPECT_EQ(host.page, nullptr);

    host.makePage(&closing);
    selectNamed(*host.page, "Used user");
    host.page->deleteButton().click();
    EXPECT_EQ(host.page, nullptr);
    // Neither New nor the removal after the message took place.
    EXPECT_EQ(
        QtRocket::Test::applicationMaterialLines(host.application),
        (std::vector<std::string>{"BULK|Used user|610.0|0.0|Woods user-defined application"}));
    EXPECT_TRUE(QtRocket::Test::documentMaterialLines(*host.design.document).empty());
    EXPECT_TRUE(host.design.document->isSaved());
}

/// Prompts that close the other designs while the page's message is open.
class ClosingDesignsPrompts final : public Gui::Test::ForwardingUserPrompts
{
public:
    ClosingDesignsPrompts(UserPrompts& delegate, PageHost& host)
      : ForwardingUserPrompts(delegate), m_host(&host)
    {
    }

    void showMessage(QWidget* parent, const Message& message) override
    {
        m_host->others.clear();
        ForwardingUserPrompts::showMessage(parent, message);
    }

private:
    PageHost* m_host;
};

TEST_F(MaterialEditPanelTest, ADeleteConvertsInTheDesignsStillOpenAfterItsMessage)
{
    // OpenRocket bug 76: every design that uses the material keeps it; the designs are asked for
    // again after the message, during which one closed.
    PageHost       host;
    const Material used =
        userMaterial(Material::Type::BULK, "Used user", 610, MaterialGroup::WOODS, false);
    host.application.addMaterial(used);
    host.design.nose->setMaterial(used);
    host.addOtherDesign(used);
    ClosingDesignsPrompts    closing(host.prompts, host);
    const MaterialEditPanel& page = host.makePage(&closing);
    selectNamed(page, "Used user");
    page.deleteButton().click();
    ASSERT_EQ(host.prompts.prompts().size(), 1U);
    // The message listed both designs, unsaved.
    EXPECT_EQ(host.prompts.prompts().front().texts.back(),
              QStringLiteral("<html>The material is currently used in the following designs and "
                             "components: <br>&lt;Unsaved&gt;: Nose<br>&lt;Unsaved&gt;: Tube<br> "
                             "<br>The material will be converted from an Application material to "
                             "a Document material.</html>"));
    EXPECT_TRUE(host.others.empty());
    EXPECT_EQ(QtRocket::Test::documentMaterialLines(*host.design.document),
              (std::vector<std::string>{"BULK|Used user|610.0|0.0|Woods user-defined document"}));
    EXPECT_TRUE(QtRocket::Test::applicationMaterialLines(host.application).empty());
}

TEST_F(MaterialEditPanelTest, AnEditOfAnApplicationMaterialKeepsItForTheOtherDesignsUsingIt)
{
    // The page's design does not use it: it gets no document material and stays saved
    // (OpenRocket bug 85); the other design that uses it keeps it as a document material.
    PageHost       host;
    const Material used =
        userMaterial(Material::Type::BULK, "Used elsewhere", 610, MaterialGroup::WOODS, false);
    host.application.addMaterial(used);
    const OpenRocketDocument& other = host.addOtherDesign(used);
    host.design.document->setSaved(true);
    const MaterialEditPanel& page = host.makePage();
    selectNamed(page, "Used elsewhere");
    Answer lighter  = answerOf(used, true);
    lighter.density = 600;
    host.prompts.answerCustomMaterial(lighter);
    page.editButton().click();
    EXPECT_EQ(
        QtRocket::Test::applicationMaterialLines(host.application),
        (std::vector<std::string>{"BULK|Used elsewhere|600.0|0.0|Woods user-defined application"}));
    EXPECT_EQ(
        QtRocket::Test::documentMaterialLines(other),
        (std::vector<std::string>{"BULK|Used elsewhere|610.0|0.0|Woods user-defined document"}));
    EXPECT_TRUE(QtRocket::Test::documentMaterialLines(*host.design.document).empty());
    EXPECT_TRUE(host.design.document->isSaved());
}

TEST_F(MaterialEditPanelTest, AnUnchangedEditOfAnApplicationMaterialTheDesignUsesConvertsIt)
{
    // As Java's: the design keeps the material as a document material, which marks it modified
    // although the dialog changed nothing (OpenRocket bug 85 counts the design's own materials).
    PageHost       host;
    const Material used =
        userMaterial(Material::Type::BULK, "Used here", 610, MaterialGroup::WOODS, false);
    host.application.addMaterial(used);
    host.design.tube->setMaterial(used);
    host.design.document->setSaved(true);
    const MaterialEditPanel& page = host.makePage();
    selectNamed(page, "Used here");
    host.prompts.answerCustomMaterial(answerOf(used, true));
    page.editButton().click();
    EXPECT_EQ(
        QtRocket::Test::applicationMaterialLines(host.application),
        (std::vector<std::string>{"BULK|Used here|610.0|0.0|Woods user-defined application"}));
    EXPECT_EQ(QtRocket::Test::documentMaterialLines(*host.design.document),
              (std::vector<std::string>{"BULK|Used here|610.0|0.0|Woods user-defined document"}));
    EXPECT_FALSE(host.design.document->isSaved());
}

TEST_F(MaterialEditPanelTest, AnEditOfADesignsCopyOfABuiltinEditsItAsADocumentMaterial)
{
    // Java decides by isDocumentMaterial() what an Edit does after OK (MaterialEditPanel.java:241
    // and 248-256): a document material that is not user-defined (here New's copy of the built-in
    // Balsa, OpenRocket bug 75) is replaced in the design's materials and in the components
    // holding it, with the dialog of a built-in material (chosen by isUserDefined()).
    PageHost       host;
    const Material balsa = host.application.findMaterial(Material::Type::BULK, "Balsa", 170, 0.23e9,
                                                         MaterialGroup::WOODS);
    ASSERT_FALSE(balsa.isUserDefined());
    host.design.tube->setMaterial(balsa);
    const MaterialEditPanel& page = host.makePage();
    Answer                   copy = answerOf(balsa, false);
    copy.name                     = QStringLiteral("balsa");
    host.prompts.answerCustomMaterial(copy);
    page.addButton().click();
    EXPECT_EQ(QtRocket::Test::documentMaterialLines(*host.design.document),
              (std::vector<std::string>{"BULK|Balsa|170.0|2.3E8|Woods built-in document"}));
    host.design.document->setSaved(true);

    selectNamed(page, "Balsa", true);
    Answer denser  = answerOf(balsa, false);
    denser.density = 200;
    host.prompts.answerCustomMaterial(denser);
    page.editButton().click();
    ASSERT_EQ(host.prompts.customMaterialRequests().size(), 2U);
    Material designCopy = balsa;
    designCopy.setDocumentMaterial(true);
    const Request& request = host.prompts.customMaterialRequests().back();
    EXPECT_EQ(request, (Request{.title         = QStringLiteral("Add a custom material"),
                                .note          = QStringLiteral("The built-in materials cannot be "
                                                                "modified."),
                                .material      = designCopy,
                                .copyTypeOnly  = false,
                                .addToDatabase = false}));
    EXPECT_TRUE(request.material.value_or(balsa).isDocumentMaterial());
    const std::vector<std::string> edited{"BULK|Balsa|200.0|2.3E8|Woods user-defined document"};
    EXPECT_EQ(QtRocket::Test::documentMaterialLines(*host.design.document), edited);
    EXPECT_EQ(QtRocket::Test::materialStateLine(host.design.tube->getMaterial(), true),
              edited.front());
    EXPECT_EQ(host.design.nose->getMaterial().getName(), "Cardboard");
    EXPECT_FALSE(host.design.document->isSaved());
    // The built-in stays in the application; the design's row is now user-defined: deletable.
    EXPECT_TRUE(QtRocket::Test::applicationMaterialLines(host.application).empty());
    EXPECT_GE(rowNamed(page, "Balsa"), 0);
    EXPECT_LT(rowNamed(page, "Balsa"), rowNamed(page, "Balsa", true));
    selectNamed(page, "Balsa", true);
    EXPECT_EQ(buttonStates(page), (std::array{true, true, true, true}));
}

TEST_F(MaterialEditPanelTest, AnUnchangedEditOfABuiltinWithAddUntickedGivesTheDesignACopyOfIt)
{
    // OpenRocket bug 74: the built-in stays in the application, and findMaterial(), run before any
    // removal, finds it, so the design gets a copy of the built-in that is not user-defined; Delete
    // and Revert all leave such a row (as Java's do every one), and an Edit with Add ticked
    // removes it again (the application does not take the built-in twice).
    PageHost host;
    host.design.document->setSaved(true);
    const MaterialEditPanel& page = host.makePage();
    const int                rows = page.model().rowCount();
    selectNamed(page, "Aluminum");
    const Material aluminum = page.model().material(page.selectedRow());
    ASSERT_FALSE(aluminum.isUserDefined());
    host.prompts.answerCustomMaterial(answerOf(aluminum, false));
    page.editButton().click();
    EXPECT_EQ(QtRocket::Test::documentMaterialLines(*host.design.document),
              (std::vector<std::string>{"BULK|Aluminum|2700.0|2.6E10|Metals built-in document"}));
    EXPECT_TRUE(QtRocket::Test::applicationMaterialLines(host.application).empty());
    EXPECT_EQ(page.model().rowCount(), rows + 1);
    EXPECT_FALSE(host.design.document->isSaved());
    selectNamed(page, "Aluminum", true);
    EXPECT_EQ(buttonStates(page), (std::array{true, true, false, false}));

    host.design.document->setSaved(true);
    host.prompts.answerCustomMaterial(answerOf(aluminum, true));
    page.editButton().click();
    EXPECT_TRUE(QtRocket::Test::documentMaterialLines(*host.design.document).empty());
    EXPECT_TRUE(QtRocket::Test::applicationMaterialLines(host.application).empty());
    EXPECT_EQ(page.model().rowCount(), rows);
    EXPECT_FALSE(host.design.document->isSaved());
}

TEST_F(MaterialEditPanelTest, RevertAllKeepsTheMaterialsEveryDesignUses)
{
    // OpenRocket bug 81: an application material in use becomes a document material of every
    // design that uses it; the design's own unused user material goes.
    PageHost       host;
    const Material used =
        userMaterial(Material::Type::BULK, "Used twice", 610, MaterialGroup::WOODS, false);
    host.application.addMaterial(used);
    host.application.addMaterial(
        userMaterial(Material::Type::LINE, "Unused line", 0.003, MaterialGroup::OTHER, false));
    host.design.nose->setMaterial(used);
    const OpenRocketDocument& other = host.addOtherDesign(used);
    host.design.document->getDocumentMaterials().addMaterial(
        userMaterial(Material::Type::SURFACE, "Unused doc", 0.02, MaterialGroup::CUSTOM, true));
    host.design.document->setSaved(true);
    const MaterialEditPanel& page = host.makePage();
    host.prompts.answerYesNo(true);
    page.revertButton().click();
    ASSERT_EQ(host.prompts.prompts().size(), 1U);
    EXPECT_EQ(host.prompts.prompts().front().title, QStringLiteral("Revert all?"));
    EXPECT_EQ(host.prompts.prompts().front().texts,
              (QStringList{QStringLiteral("WARNING"),
                           QStringLiteral("Delete all user-defined materials?")}));
    EXPECT_TRUE(QtRocket::Test::applicationMaterialLines(host.application).empty());
    const std::vector<std::string> converted{
        "BULK|Used twice|610.0|0.0|Woods user-defined document"};
    EXPECT_EQ(QtRocket::Test::documentMaterialLines(*host.design.document), converted);
    EXPECT_EQ(QtRocket::Test::documentMaterialLines(other), converted);
    // The design's materials changed (OpenRocket bug 85: only then is it marked modified).
    EXPECT_FALSE(host.design.document->isSaved());
    // The converted material is a user-defined document material: Revert all stays enabled.
    EXPECT_TRUE(page.revertButton().isEnabled());
}

TEST_F(MaterialEditPanelTest, TheOpenDesignsIncludeThePagesOwn)
{
    // With no open designs given, the page's design is the one that uses a material.
    PageHost       host;
    const Material used =
        userMaterial(Material::Type::BULK, "Used user", 610, MaterialGroup::WOODS, false);
    host.application.addMaterial(used);
    host.design.tube->setMaterial(used);
    const MaterialEditPanel page(*host.design.document, host.application, host.prompts, {},
                                 nullptr);
    selectNamed(page, "Used user");
    page.deleteButton().click();
    ASSERT_EQ(host.prompts.prompts().size(), 1U);
    EXPECT_EQ(host.prompts.prompts().front().title,
              QStringLiteral("Material used by component(s)"));
    EXPECT_EQ(QtRocket::Test::documentMaterialLines(*host.design.document),
              (std::vector<std::string>{"BULK|Used user|610.0|0.0|Woods user-defined document"}));
}

TEST_F(MaterialEditPanelTest, TheInUseListEscapesTheNamesOfComponentsAndFiles)
{
    // OpenRocket bug 84.
    const QtRocket::Test::MaterialsScenarioDesign saved(false);
    saved.document->setFile(std::filesystem::path("a&b <1>.ork"));
    saved.tube->setName("Tube <A&B>");
    const QtRocket::Test::MaterialsScenarioDesign   unsaved(false);
    const std::vector<MaterialEditPanel::DesignUse> uses{
        {.document = saved.document.get(), .components = {saved.nose, saved.tube}},
        {.document = unsaved.document.get(), .components = {unsaved.nose}}};
    EXPECT_EQ(
        MaterialEditPanel::designComponentsText(uses),
        QStringLiteral("a&amp;b &lt;1&gt;.ork: Nose, Tube &lt;A&amp;B&gt;<br>&lt;Unsaved&gt;: "
                       "Nose<br>"));
}

TEST_F(MaterialEditPanelTest, ABuiltinMaterialCannotBeDeleted)
{
    PageHost                 host;
    const MaterialEditPanel& page = host.makePage();
    selectNamed(page, "Aluminum");
    EXPECT_FALSE(page.deleteButton().isEnabled());
    page.deleteButton().click();
    EXPECT_TRUE(host.prompts.prompts().empty());
    EXPECT_GE(rowNamed(page, "Aluminum"), 0);
}

}  // namespace

}  // namespace QtRocket::Gui

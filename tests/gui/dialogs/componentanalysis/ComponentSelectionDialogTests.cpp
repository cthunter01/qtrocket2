// The component analysis' component chooser (OpenRocket's ComponentSelectionDialog; OpenRocket
// has no JUnit test of it): its title, size, tree and buttons, and what Confirm selection, Cancel
// and Escape give back. The tree itself (SelectableComponentTreeView, bug 134) has its own tests.

#include "QtRocket/gui/dialogs/componentanalysis/ComponentSelectionDialog.h"

#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <QDialog>
#include <QItemSelectionModel>
#include <QPushButton>
#include <QSize>
#include <QString>
#include <QTest>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "NextModalDialog.h"
#include "QtRocket/componentanalysis/CADataType.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/tree/SelectableComponentTreeView.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Uuid.h"
#include "TestGuiServices.h"
#include "dialogs/componentanalysis/ComponentAnalysisTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using ComponentSelectionDialogTest = Gui::Test::GuiTest;

/// The ids of the components of @p rocket that have values of the roll forcing coefficient (the
/// rocket, its stage and the fin set of TestRockets' Estes Alpha III), in their order.
[[nodiscard]] std::vector<Uuid> rollComponentIds(const Rocket& rocket)
{
    std::vector<Uuid> ids;
    for (const RocketComponent* const component : CADataType::calculateComponentsForType(
             rocket.getSelectedConfiguration(),
             CADataType::get(CADataTypeId::ROLL_FORCING_COEFFICIENT)))
    {
        ids.push_back(component->getId());
    }
    return ids;
}

/// Selects the row of the component @p id in @p dialog's tree (a click toggles it).
void toggleRow(const ComponentSelectionDialog& dialog, const Uuid& id)
{
    const SelectableComponentTreeView& tree = dialog.componentTree();
    tree.selectionModel()->select(tree.rowOf(id), QItemSelectionModel::Toggle);
}

/// What a chooser gave: "none" (not confirmed) or the number of the components confirmed, "<n>
/// confirmed" (GCC's -O3 sees a null dereference in an EXPECT_EQ of an optional vector).
[[nodiscard]] std::string choiceText(const std::optional<std::vector<Uuid>>& choice)
{
    return choice.has_value() ? std::to_string(choice->size()) + " confirmed" : "none";
}

TEST_F(ComponentSelectionDialogTest, TheChooserIsOpenRockets)
{
    Gui::Test::TestGuiServices                services;
    const std::unique_ptr<OpenRocketDocument> document = Gui::Test::caEstesAlphaIIIDocument();
    const std::vector<Uuid>                   offered  = rollComponentIds(document->getRocket());
    ASSERT_EQ(offered.size(), 3U);

    // The fin set chosen before; its stage offered, an unoffered one ignored.
    const Uuid                     noseId = document->getRocket().getChild(0).getChild(0).getId();
    const ComponentSelectionDialog dialog(*document, services.preferences(), offered,
                                          {offered.at(2), noseId}, nullptr);
    EXPECT_EQ(dialog.windowTitle(), QStringLiteral("Select Components"));
    EXPECT_TRUE(dialog.isModal());
    EXPECT_EQ(dialog.size(),
              QSize(ComponentSelectionDialog::kWidth, ComponentSelectionDialog::kHeight));
    EXPECT_EQ(dialog.size(), QSize(400, 500));
    EXPECT_EQ(dialog.componentTree().objectName(), QStringLiteral("componentTree"));
    EXPECT_EQ(dialog.confirmButton().text(), QStringLiteral("Confirm selection"));
    EXPECT_EQ(dialog.cancelButton().text(), QStringLiteral("Cancel"));
    EXPECT_FALSE(dialog.confirmButton().autoDefault());
    EXPECT_FALSE(dialog.cancelButton().autoDefault());
    EXPECT_TRUE(dialog.componentTree().isOffered(offered.at(0)));
    EXPECT_FALSE(dialog.componentTree().isOffered(noseId));
    EXPECT_EQ(dialog.componentTree().selectedComponentIds(), (std::vector<Uuid>{offered.at(2)}));
    EXPECT_EQ(choiceText(dialog.selectedComponents()), "none");

    // Confirm selection: the components selected, in the order they were selected.
    toggleRow(dialog, offered.at(1));
    QTest::mouseClick(&dialog.confirmButton(), Qt::LeftButton);
    EXPECT_EQ(dialog.result(), QDialog::Accepted);
    EXPECT_EQ(choiceText(dialog.selectedComponents()), "2 confirmed");
    EXPECT_EQ(dialog.selectedComponents().value_or(std::vector<Uuid>{}),
              (std::vector<Uuid>{offered.at(2), offered.at(1)}));
}

/// ComponentSelectionDialog::choose() over @p document's components @p offered, @p initial
/// selected, answered by @p action (a test failure when it does not act).
[[nodiscard]] std::optional<std::vector<Uuid>> chooseAnswered(
    OpenRocketDocument& document, const Preferences& preferences, const std::vector<Uuid>& offered,
    const std::vector<Uuid>& initial, Gui::Test::NextModalDialog::Action action)
{
    const Gui::Test::NextModalDialog answer(std::move(action));
    std::optional<std::vector<Uuid>> chosen =
        ComponentSelectionDialog::choose(nullptr, document, preferences, offered, initial);
    EXPECT_TRUE(answer.acted());
    return chosen;
}

/// Unselects the first selected row of the chooser @p shown and confirms.
void confirmNothing(QWidget& shown)
{
    const auto& dialog = dynamic_cast<ComponentSelectionDialog&>(shown);
    toggleRow(dialog, dialog.componentTree().selectedComponentIds().at(0));
    dialog.confirmButton().click();
}

/// Cancels the chooser @p shown.
void cancel(QWidget& shown)
{
    dynamic_cast<ComponentSelectionDialog&>(shown).cancelButton().click();
}

/// Escape in @p shown.
void escape(QWidget& shown)
{
    QTest::keyClick(&shown, Qt::Key_Escape);
}

TEST_F(ComponentSelectionDialogTest, ChooseGivesTheConfirmedComponentsAndNothingForCancel)
{
    Gui::Test::TestGuiServices                services;
    const std::unique_ptr<OpenRocketDocument> document = Gui::Test::caEstesAlphaIIIDocument();
    const std::vector<Uuid>                   offered  = rollComponentIds(document->getRocket());
    ASSERT_EQ(offered.size(), 3U);
    // Nothing selected and confirmed: an empty choice (the caller's rocket).
    EXPECT_EQ(choiceText(chooseAnswered(*document, services.preferences(), offered, {offered.at(2)},
                                        confirmNothing)),
              "0 confirmed");
    EXPECT_EQ(choiceText(chooseAnswered(*document, services.preferences(), offered, {offered.at(2)},
                                        cancel)),
              "none");
    // Escape, QtRocket's (OpenRocket's chooser has no key for it), as the window's close button:
    // Java's null.
    EXPECT_EQ(choiceText(chooseAnswered(*document, services.preferences(), offered, {}, escape)),
              "none");
}

}  // namespace

}  // namespace QtRocket::Gui

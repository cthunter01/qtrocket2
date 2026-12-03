#include "exit/OpenDesignAppearanceChecks.h"

#include <algorithm>
#include <cstddef>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <QAction>
#include <QCoreApplication>
#include <QEvent>
#include <QPushButton>

#include "QtRocket/document/DecalImage.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/binding/ComponentSelection.h"
#include "QtRocket/gui/configdialog/ComponentConfigDialog.h"
#include "QtRocket/gui/configdialog/RocketComponentConfig.h"
#include "QtRocket/gui/main/DesignPanel.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/tree/DocumentSelectionModel.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/ModId.h"
#include "QtRocket/util/Uuid.h"
#include "configdialog/AppearancePanelPinChecks.h"
#include "goldens/AppearancePanelPins.h"

namespace QtRocket::Gui::Test
{

namespace
{

using QtRocket::Test::AppearancePanelDesignPin;
using QtRocket::Test::AppearancePanelDialogPin;
using QtRocket::Test::AppearancePanelPins;

/// The components of @p rocket in tree order (the rocket's pre-order, the Rocket first).
[[nodiscard]] std::vector<const RocketComponent*> componentsInOrder(const Rocket& rocket)
{
    std::vector<const RocketComponent*> components;
    rocket.forEach(
        [&components](const RocketComponent& component) { components.push_back(&component); });
    return components;
}

/// Their ids, by which a component is looked up again after a dialog (a dialog may change what a
/// component holds, never which components there are).
[[nodiscard]] std::vector<Uuid> idsInOrder(const Rocket& rocket)
{
    std::vector<Uuid> ids;
    for (const RocketComponent* const component : componentsInOrder(rocket))
    {
        ids.push_back(component->getId());
    }
    return ids;
}

/// The design panel of @p window (every design window has one).
[[nodiscard]] DesignPanel& designPanelIn(const MainWindow& window)
{
    DesignPanel* const panel = window.componentDesignPanel();
    QTROCKET_ASSERT(panel != nullptr);
    return *panel;
}

/// The differences of @p rocket's components from the pins' components of @p design.
[[nodiscard]] std::string componentDifferences(const Rocket&                   rocket,
                                               const AppearancePanelDesignPin& design)
{
    const std::vector<const RocketComponent*> components = componentsInOrder(rocket);
    if (components.size() != design.components.size())
    {
        return std::format("{} components, OpenRocket's tree {}\n", components.size(),
                           design.components.size());
    }
    std::string differences;
    for (std::size_t i = 0; i < components.size(); ++i)
    {
        const RocketComponent& component = *components[i];
        const auto&            pin       = design.components[i];
        if (className(component.kind()) != pin.className || component.getName() != pin.name ||
            component.isMassive() != pin.massive)
        {
            differences += std::format("component {}: {} '{}' massive {}, OpenRocket {} '{}' {}\n",
                                       i, className(component.kind()), component.getName(),
                                       component.isMassive(), pin.className, pin.name, pin.massive);
        }
    }
    return differences;
}

/// What QtRocket's tab differs in by design for @p design of @p document.
[[nodiscard]] AppearancePinExpectations expectationsOf(const AppearancePanelDesignPin& design,
                                                       const OpenRocketDocument&       document)
{
    AppearancePinExpectations expectations;
    expectations.refusedDecals = std::ranges::find(kAppearanceRefusedDecalDesigns, design.name) !=
                                 kAppearanceRefusedDecalDesigns.end();
    expectations.qtRocketTextureItems.emplace_back("<none>");
    for (const std::shared_ptr<DecalImage>& pointer : document.getDecalList())
    {
        const DecalImage& image = *pointer;
        expectations.qtRocketTextureItems.push_back(image.getName());
    }
    return expectations;
}

/// The differences of the components @p dialog edits from @p selected (its main component first).
[[nodiscard]] std::string editedDifferences(const ComponentConfigDialog&         dialog,
                                            const std::vector<RocketComponent*>& selected)
{
    const ComponentSelection&           selection = *dialog.configurator().selection();
    std::vector<const RocketComponent*> edited{&selection.getMain()};
    for (const RocketComponent* const other : selection.getOthers())
    {
        edited.push_back(other);
    }
    const std::vector<const RocketComponent*> expected(selected.begin(), selected.end());
    return edited == expected ? std::string()
                              : std::format("it edits {} components, not the {} selected\n",
                                            edited.size(), expected.size());
}

/// The differences of the dialog of @p pin, opened in @p window (whose components in tree order
/// have the ids @p ids) as the user opens it, from OpenRocket's; the dialog is cancelled.
[[nodiscard]] std::string dialogDifferences(const MainWindow& window, const std::vector<Uuid>& ids,
                                            const AppearancePanelPins&       pins,
                                            const AppearancePanelDialogPin&  pin,
                                            const AppearancePinExpectations& expectations)
{
    Rocket&                       rocket = window.document().getRocket();
    std::vector<RocketComponent*> selected;
    selected.push_back(pin.component < ids.size() ? rocket.findComponent(ids[pin.component])
                                                  : nullptr);
    for (const std::size_t other : pin.with)
    {
        selected.push_back(other < ids.size() ? rocket.findComponent(ids[other]) : nullptr);
    }
    if (std::ranges::find(selected, nullptr) != selected.end())
    {
        return std::format("#{}: no component\n", pin.component);
    }
    const std::string name = selected.front()->getName();
    // OpenRocket's probe opened each dialog with rememberPreviousTab false; the tree's Edit opens
    // it with true, which selects the tab of the dialog before: forgotten first.
    ComponentConfigDialog::forgetPreviousDialogs();
    designPanelIn(window).selection().setSelectedComponents(selected);
    const ModId modId = rocket.getModId();
    window.menus().editAction()->trigger();
    const ComponentConfigDialog* const dialog = ComponentConfigDialog::dialog();
    std::string                        differences;
    if (dialog == nullptr)
    {
        differences = "no dialog\n";
    }
    else
    {
        differences = editedDifferences(*dialog, selected) +
                      appearanceDialogDifferences(*dialog, pins, pin, expectations,
                                                  rocket.getModId() != modId);
        dialog->configurator().cancelButton().click();
        if (ComponentConfigDialog::isDialogVisible())
        {
            differences += "Cancel left the dialog open\n";
        }
    }
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    return differences.empty()
               ? std::string()
               : std::format("#{} {}{}:\n{}", pin.component, name,
                             pin.with.empty() ? "" : " (multi-component edit)", differences);
}

/// The tree index @p token writes in decimal digits; nullopt when it is no such index.
[[nodiscard]] std::optional<std::size_t> indexOf(std::string_view token)
{
    constexpr std::size_t kBase = 10;
    if (token.empty())
    {
        return std::nullopt;
    }
    std::size_t index = 0;
    for (const char digit : token)
    {
        if (digit < '0' || digit > '9')
        {
            return std::nullopt;
        }
        index = (index * kBase) + static_cast<std::size_t>(digit - '0');
    }
    return index;
}

/// The groups of a SameColorGroupsPin: their tree indices; nullopt when the text is not one.
[[nodiscard]] std::optional<std::vector<std::vector<std::size_t>>> parseGroups(
    std::string_view text)
{
    std::vector<std::vector<std::size_t>> groups(1);
    while (!text.empty())
    {
        const std::size_t      end   = std::min(text.find(' '), text.size());
        const std::string_view token = text.substr(0, end);
        text.remove_prefix(std::min(end + 1, text.size()));
        if (token == "|")
        {
            groups.emplace_back();
            continue;
        }
        const std::optional<std::size_t> index = indexOf(token);
        if (!index.has_value())
        {
            return std::nullopt;
        }
        groups.back().push_back(*index);
    }
    return groups;
}

/// The line of a selection: "<index>:" followed by the indices of @p selection.
[[nodiscard]] std::string selectionLine(std::size_t                     index,
                                        const std::vector<std::size_t>& selection)
{
    std::string line = std::format("{}:", index);
    for (const std::size_t selected : selection)
    {
        line += std::format(" {}", selected);
    }
    return line;
}

/// OpenRocket's selection of the massive component @p index of @p groups: itself, then the rest
/// of its group in tree order; nullopt when it is in no group.
[[nodiscard]] std::optional<std::vector<std::size_t>> selectionOf(
    std::size_t index, const std::vector<std::vector<std::size_t>>& groups)
{
    for (const std::vector<std::size_t>& group : groups)
    {
        if (std::ranges::find(group, index) == group.end())
        {
            continue;
        }
        std::vector<std::size_t> selection{index};
        std::vector<std::size_t> rest = group;
        std::erase(rest, index);
        std::ranges::sort(rest);
        selection.insert(selection.end(), rest.begin(), rest.end());
        return selection;
    }
    return std::nullopt;
}

}  // namespace

std::string appearanceTabDifferences(const MainWindow& window, const AppearancePanelPins& pins,
                                     const AppearancePanelDesignPin& design)
{
    const Rocket& rocket      = window.document().getRocket();
    std::string   differences = componentDifferences(rocket, design);
    if (!differences.empty())
    {
        return differences;
    }
    const std::vector<Uuid>         ids          = idsInOrder(rocket);
    const AppearancePinExpectations expectations = expectationsOf(design, window.document());
    for (const AppearancePanelDialogPin& pin : design.dialogs)
    {
        differences += dialogDifferences(window, ids, pins, pin, expectations);
    }
    return differences;
}

std::vector<std::string> sameColorSelectionLines(const MainWindow& window)
{
    const Rocket&            rocket    = window.document().getRocket();
    const std::vector<Uuid>  ids       = idsInOrder(rocket);
    DocumentSelectionModel&  selection = designPanelIn(window).selection();
    QAction&                 action    = *window.menus().selectSameColorAction();
    std::vector<std::string> lines;
    for (std::size_t i = 0; i < ids.size(); ++i)
    {
        const RocketComponent* const component = rocket.findComponent(ids[i]);
        if (component == nullptr)
        {
            lines.push_back(std::format("{}: gone", i));
            continue;
        }
        selection.setSelectedComponent(*component);
        if (!action.isEnabled())
        {
            lines.push_back(std::format("{}: disabled", i));
            continue;
        }
        action.trigger();
        std::vector<std::size_t> selected;
        for (const RocketComponent* const chosen : selection.selectedComponents())
        {
            selected.push_back(
                static_cast<std::size_t>(std::ranges::find(ids, chosen->getId()) - ids.begin()));
        }
        lines.push_back(selectionLine(i, selected));
    }
    selection.clearComponentSelection();
    return lines;
}

std::vector<std::string> expectedSameColorSelectionLines(const AppearancePanelDesignPin& design,
                                                         std::string_view                groups)
{
    const std::optional<std::vector<std::vector<std::size_t>>> parsed = parseGroups(groups);
    if (!parsed.has_value())
    {
        return {std::format("not groups: '{}'", groups)};
    }
    const std::vector<QtRocket::Test::AppearancePanelComponentPin>& components = design.components;
    std::vector<std::string>                                        lines;
    for (std::size_t i = 0; i < components.size(); ++i)
    {
        if (!components[i].massive)
        {
            lines.push_back(std::format("{}: disabled", i));
            continue;
        }
        const std::optional<std::vector<std::size_t>> selection = selectionOf(i, *parsed);
        lines.push_back(selection.has_value() ? selectionLine(i, *selection)
                                              : std::format("{}: in no group", i));
    }
    for (const std::vector<std::size_t>& group : *parsed)
    {
        for (const std::size_t index : group)
        {
            if (index >= components.size())
            {
                lines.push_back(std::format("group index {} of no component", index));
            }
        }
    }
    return lines;
}

}  // namespace QtRocket::Gui::Test

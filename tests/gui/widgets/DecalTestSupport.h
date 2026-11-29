#pragma once

// What the tests of the Appearance tab's texture section build on (the decal list, its combo box
// and preview, the file actions): the tab's model of some components with the ObjectSelection the
// tab binds over, the components of a design by name, the decal fixtures (tests/data/decals) and
// the texts of a list model's items.

#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include <QStringList>
#include <QtContainerFwd>

class QAbstractItemModel;

namespace QtRocket
{
class OpenRocketDocument;
class RocketComponent;
}  // namespace QtRocket

namespace QtRocket::Gui
{
class AppearanceEditing;
class ObjectSelection;
}  // namespace QtRocket::Gui

namespace QtRocket::Gui::Test
{

/// The Appearance tab's model of a main component and others (AppearanceEditing over a
/// ComponentSelection of them) and the ObjectSelection of it that the tab's fields, its texture
/// combo boxes and their models are made over (ObjectSelection::make<AppearanceEditing>()).
class AppearanceSection
{
public:
    explicit AppearanceSection(RocketComponent&                  main,
                               std::span<RocketComponent* const> others = {});
    ~AppearanceSection();
    AppearanceSection(const AppearanceSection&)            = delete;
    AppearanceSection& operator=(const AppearanceSection&) = delete;
    AppearanceSection(AppearanceSection&&)                 = delete;
    AppearanceSection& operator=(AppearanceSection&&)      = delete;

    /// The model; a BugError once destroyModel() destroyed it.
    [[nodiscard]] AppearanceEditing&                      editing() const;
    [[nodiscard]] const std::shared_ptr<ObjectSelection>& selection() const noexcept
    {
        return m_selection;
    }

    /// Destroys the model, as the tab does when its dialog goes: the selection is invalid from
    /// then on.
    void destroyModel() noexcept;

private:
    std::unique_ptr<AppearanceEditing> m_editing;
    std::shared_ptr<ObjectSelection>   m_selection;
};

/// The first component of @p document's rocket in tree order named @p name; a test failure and the
/// rocket itself when there is none.
[[nodiscard]] RocketComponent& componentNamed(OpenRocketDocument& document, std::string_view name);

/// The decal fixture @p file (tests/data/decals/<file>) copied into @p directory, which is made
/// when it does not exist: the copy's path.
std::filesystem::path copyDecalFixture(std::string_view             file,
                                       const std::filesystem::path& directory);

/// The image of the outside decal of @p component, or nullopt for no appearance or no decal.
[[nodiscard]] std::optional<std::string> outsideImageOf(const RocketComponent& component);

/// The display texts of the rows of @p model, in order.
[[nodiscard]] QStringList itemTexts(const QAbstractItemModel& model);

}  // namespace QtRocket::Gui::Test

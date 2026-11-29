#include "widgets/DecalTestSupport.h"

#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include <QAbstractItemModel>
#include <QModelIndex>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <Qt>
#include <QtContainerFwd>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/binding/AppearanceEditing.h"
#include "QtRocket/gui/binding/ComponentSelection.h"
#include "QtRocket/gui/binding/ObjectSelection.h"
#include "QtRocket/rocket/Appearance.h"
#include "QtRocket/rocket/Decal.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/BugError.h"
#include "TestPaths.h"

namespace QtRocket::Gui::Test
{

AppearanceSection::AppearanceSection(RocketComponent&                  main,
                                     std::span<RocketComponent* const> others)
  : m_editing(
        std::make_unique<AppearanceEditing>(std::make_shared<ComponentSelection>(main, others))),
    m_selection(ObjectSelection::make<AppearanceEditing>(*m_editing))
{
}

AppearanceSection::~AppearanceSection() = default;

AppearanceEditing& AppearanceSection::editing() const
{
    QTROCKET_ASSERT(m_editing != nullptr);
    return *m_editing;
}

void AppearanceSection::destroyModel() noexcept
{
    m_editing.reset();
}

RocketComponent& componentNamed(OpenRocketDocument& document, std::string_view name)
{
    Rocket& rocket = document.getRocket();
    for (RocketComponent& component : rocket.subtree())
    {
        if (component.getName() == name)
        {
            return component;
        }
    }
    ADD_FAILURE() << "no component named " << name;
    return rocket;
}

std::filesystem::path copyDecalFixture(std::string_view             file,
                                       const std::filesystem::path& directory)
{
    std::filesystem::create_directories(directory);
    const std::filesystem::path target = directory / std::filesystem::path(file);
    std::filesystem::copy_file(
        QtRocket::Test::testDataDir() / "decals" / std::filesystem::path(file), target,
        std::filesystem::copy_options::overwrite_existing);
    return target;
}

std::optional<std::string> outsideImageOf(const RocketComponent& component)
{
    const std::optional<Appearance>& appearance = component.getAppearance();
    if (!appearance.has_value() || !appearance->getTexture().has_value())
    {
        return std::nullopt;
    }
    return appearance->getTexture()->getImageName();
}

QStringList itemTexts(const QAbstractItemModel& model)
{
    QStringList texts;
    for (int row = 0; row < model.rowCount(); ++row)
    {
        texts.append(model.data(model.index(row, 0), Qt::DisplayRole).toString());
    }
    return texts;
}

}  // namespace QtRocket::Gui::Test

// The icon resources of the GUI (gui/resources/CMakeLists.txt): every file listed there is in
// the program and loads, and no file is there that nothing names.

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QImage>
#include <QString>
#include <QStringList>
#include <QSvgRenderer>
#include <QtContainerFwd>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/util/ComponentIcons.h"
#include "QtRocket/gui/util/Icons.h"
#include "QtRocket/gui/util/SimulationIcons.h"
#include "QtRocket/gui/util/ThemeColors.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/MassComponent.h"

namespace QtRocket::Gui
{

namespace
{

using IconResources = Test::GuiTest;
using Theme         = ThemeColors::Theme;

/// Every file under :/icons, sorted.
QStringList iconResources()
{
    QStringList  files;
    QDirIterator iterator(QStringLiteral(":/icons"), QDir::Files, QDirIterator::Subdirectories);
    while (iterator.hasNext())
    {
        files.append(iterator.next());
    }
    files.sort();
    return files;
}

/// The resources that do not load: an SVG QSvgRenderer cannot read, a PNG QImage cannot.
QStringList unreadableResources(const QStringList& files)
{
    QStringList unreadable;
    for (const QString& file : files)
    {
        const bool svg      = file.endsWith(QStringLiteral(".svg"));
        const bool readable = svg ? QSvgRenderer(file).isValid() : !QImage(file).isNull();
        if (!readable)
        {
            unreadable.append(file);
        }
    }
    return unreadable;
}

/// Every resource the code names: the icons, the component icons of both themes, the window
/// icons, the About and License dialogs' logo, the simulations' status and event icons, the
/// expression builder's LEDs.
QStringList namedResources()
{
    QStringList named;
    for (const Icons::Id id : Icons::kAllIds)
    {
        named.append(Icons::resourcePath(id));
    }
    for (const Theme theme : {Theme::LIGHT, Theme::DARK})
    {
        for (const ComponentKind kind : kAllComponentKinds)
        {
            const QString name = ComponentIcons::iconName(kind, theme);
            if (!name.isEmpty())
            {
                named.append(ComponentIcons::resourcePath(name, false));
                named.append(ComponentIcons::resourcePath(name, true));
            }
        }
        for (const MassComponent::MassComponentType type : MassComponent::kAllMassComponentTypes)
        {
            named.append(
                ComponentIcons::resourcePath(ComponentIcons::massTypeIconName(type, theme), false));
        }
    }
    named.append(Icons::windowIconResources());
    named.append(Icons::applicationLogoResource());
    named.append(SimulationIcons::resourcePaths());
    named.append(Icons::ledResource(Icons::Led::GREEN));
    named.append(Icons::ledResource(Icons::Led::RED));
    named.sort();
    named.removeDuplicates();
    return named;
}

TEST_F(IconResources, HoldTheSvgsTheComponentIconsTheWindowIconsAndTheSimulationsPngs)
{
    // The SVGs: 39 of Milestones 2 and 3, 9 of Milestone 4, 7 of Milestone 5, 1 of Milestone 7
    // (the Monte Carlo icon), 2 of Milestone 8 (the File menu's export and print icons), 1 of
    // Milestone 9 (Help > Bug report's). The window icons and the About and License dialogs' logo
    // in app/.
    // The simulations' PNGs: the 3 status icons and the 3 warnings' images in status/, the 13
    // event images in events/. The expression builder's 2 LEDs in spheres/.
    const QStringList files = iconResources();
    EXPECT_EQ(files.size(), 59 + 71 + 5 + 6 + 13 + 2);
    EXPECT_EQ(files.filter(QStringLiteral(":/icons/actions/")).size(), 59);
    EXPECT_EQ(files.filter(QStringLiteral(":/icons/components/")).size(), 71);
    EXPECT_EQ(files.filter(QStringLiteral(":/icons/app/")).size(), 5);
    EXPECT_EQ(files.filter(QStringLiteral(":/icons/status/")).size(), 6);
    EXPECT_EQ(files.filter(QStringLiteral(":/icons/events/")).size(), 13);
    EXPECT_EQ(files.filter(QStringLiteral(":/icons/spheres/")).size(), 2);
}

TEST_F(IconResources, EveryResourceLoads)
{
    EXPECT_EQ(unreadableResources(iconResources()), QStringList());
}

TEST_F(IconResources, EveryResourceIsNamedByTheCodeAndEveryNameIsAResource)
{
    EXPECT_EQ(namedResources(), iconResources());
}

TEST_F(IconResources, EveryResourceNameIsInLowerCase)
{
    const QStringList files = iconResources();
    QStringList       upper;
    for (const QString& file : files)
    {
        if (QFileInfo(file).fileName() != QFileInfo(file).fileName().toLower())
        {
            upper.append(file);
        }
    }
    EXPECT_EQ(upper, QStringList());
}

}  // namespace

}  // namespace QtRocket::Gui

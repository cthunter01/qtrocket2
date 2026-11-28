#include "QtRocket/gui/util/ThemePalettes.h"

#include <array>
#include <cstddef>

#include <QColor>
#include <QPalette>
#include <QRgb>

#include "QtRocket/gui/util/ThemeColors.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

namespace
{

/// The colour of a role in the Active and Inactive groups and in the Disabled group, as
/// 0xAARRGGBB.
struct RoleColors
{
    QPalette::ColorRole role;
    QRgb                normal;
    QRgb                disabled;
};

/// The roles a palette of QtRocket sets besides the bevel roles (Light, Midlight, Dark, Mid,
/// Shadow), which follow below.
constexpr std::size_t kColorRoles = 16;

/// Fusion's light palette (QFusionStyle::standardPalette() on a platform that is not dark).
constexpr std::array<RoleColors, kColorRoles> kLight{{
    {.role = QPalette::WindowText, .normal = 0xff000000, .disabled = 0xffbebebe},
    {.role = QPalette::Button, .normal = 0xffefefef, .disabled = 0xffefefef},
    {.role = QPalette::Text, .normal = 0xff000000, .disabled = 0xffbebebe},
    {.role = QPalette::BrightText, .normal = 0xffffffff, .disabled = 0xffffffff},
    {.role = QPalette::ButtonText, .normal = 0xff000000, .disabled = 0xffbebebe},
    {.role = QPalette::Base, .normal = 0xffffffff, .disabled = 0xffefefef},
    {.role = QPalette::Window, .normal = 0xffefefef, .disabled = 0xffefefef},
    {.role = QPalette::Highlight, .normal = 0xff308cc6, .disabled = 0xff919191},
    {.role = QPalette::HighlightedText, .normal = 0xffffffff, .disabled = 0xffffffff},
    {.role = QPalette::Link, .normal = 0xff0000ff, .disabled = 0xff0000ff},
    {.role = QPalette::LinkVisited, .normal = 0xffff00ff, .disabled = 0xffff00ff},
    {.role = QPalette::AlternateBase, .normal = 0xfff7f7f7, .disabled = 0xfff7f7f7},
    {.role = QPalette::ToolTipBase, .normal = 0xffffffdc, .disabled = 0xffffffdc},
    {.role = QPalette::ToolTipText, .normal = 0xff000000, .disabled = 0xff000000},
    {.role = QPalette::PlaceholderText, .normal = 0x80000000, .disabled = 0x80000000},
    {.role = QPalette::Accent, .normal = 0xff308cc6, .disabled = 0xff919191},
}};

/// Fusion's light bevel roles.
constexpr std::array<RoleColors, 5> kLightBevels{{
    {.role = QPalette::Light, .normal = 0xffffffff, .disabled = 0xffffffff},
    {.role = QPalette::Midlight, .normal = 0xffcacaca, .disabled = 0xffcacaca},
    {.role = QPalette::Dark, .normal = 0xff9f9f9f, .disabled = 0xffbebebe},
    {.role = QPalette::Mid, .normal = 0xffb8b8b8, .disabled = 0xffb8b8b8},
    {.role = QPalette::Shadow, .normal = 0xff767676, .disabled = 0xffb1b1b1},
}};

/// FlatLaf Dark's window and button colours, which Qt derives the dark bevel roles from.
constexpr QRgb kDarkWindow = 0xff3c3f41;
constexpr QRgb kDarkButton = 0xff4e5052;

/// FlatLaf Dark's palette (the class comment of ThemePalettes names each key).
constexpr std::array<RoleColors, kColorRoles> kDark{{
    {.role = QPalette::WindowText, .normal = 0xffdddddd, .disabled = 0xffa6a6a6},
    {.role = QPalette::Button, .normal = kDarkButton, .disabled = 0xff3c3f41},
    {.role = QPalette::Text, .normal = 0xffdddddd, .disabled = 0xffa6a6a6},
    {.role = QPalette::BrightText, .normal = 0xffffffff, .disabled = 0xffffffff},
    {.role = QPalette::ButtonText, .normal = 0xffdddddd, .disabled = 0xffa6a6a6},
    {.role = QPalette::Base, .normal = 0xff46494b, .disabled = 0xff3c3f41},
    {.role = QPalette::Window, .normal = kDarkWindow, .disabled = kDarkWindow},
    {.role = QPalette::Highlight, .normal = 0xff4b6eaf, .disabled = 0xff0f2a3d},
    {.role = QPalette::HighlightedText, .normal = 0xffeeeeee, .disabled = 0xffa6a6a6},
    {.role = QPalette::Link, .normal = 0xff579bf6, .disabled = 0xff579bf6},
    {.role = QPalette::LinkVisited, .normal = 0xff579bf6, .disabled = 0xff579bf6},
    {.role = QPalette::AlternateBase, .normal = 0xff414446, .disabled = 0xff414446},
    {.role = QPalette::ToolTipBase, .normal = 0xff1e2021, .disabled = 0xff1e2021},
    {.role = QPalette::ToolTipText, .normal = 0xffdddddd, .disabled = 0xffdddddd},
    {.role = QPalette::PlaceholderText, .normal = 0xffa6a6a6, .disabled = 0xffa6a6a6},
    {.role = QPalette::Accent, .normal = 0xff4b6eaf, .disabled = 0xff0f2a3d},
}};

/// The colour groups: Active and Inactive take a role's normal colour, Disabled its disabled one.
constexpr std::array kAllGroups{QPalette::Active, QPalette::Inactive, QPalette::Disabled};

/// The bevel roles, which the dark palette takes from Qt's derivation.
constexpr std::array kBevelRoles{QPalette::Light, QPalette::Midlight, QPalette::Dark, QPalette::Mid,
                                 QPalette::Shadow};

/// Sets @p colors in @p palette: the normal colour in the Active and Inactive groups, the
/// disabled one in the Disabled group.
template <std::size_t N>
void setRoles(QPalette& palette, const std::array<RoleColors, N>& colors)
{
    for (const RoleColors& role : colors)
    {
        const QColor normal   = QColor::fromRgba(role.normal);
        const QColor disabled = QColor::fromRgba(role.disabled);
        palette.setColor(QPalette::Active, role.role, normal);
        palette.setColor(QPalette::Inactive, role.role, normal);
        palette.setColor(QPalette::Disabled, role.role, disabled);
    }
}

}  // namespace

QPalette ThemePalettes::light()
{
    QPalette palette;
    setRoles(palette, kLight);
    setRoles(palette, kLightBevels);
    return palette;
}

QPalette ThemePalettes::dark()
{
    // Qt's bevel roles of the button and window colours, each group as Qt derives it.
    const QPalette derived(QColor::fromRgba(kDarkButton), QColor::fromRgba(kDarkWindow));
    QPalette       palette;
    for (const QPalette::ColorRole role : kBevelRoles)
    {
        for (const QPalette::ColorGroup group : kAllGroups)
        {
            palette.setColor(group, role, derived.color(group, role));
        }
    }
    setRoles(palette, kDark);
    return palette;
}

QPalette ThemePalettes::forTheme(ThemeColors::Theme theme)
{
    switch (theme)
    {
        case ThemeColors::Theme::LIGHT:
            return light();
        case ThemeColors::Theme::DARK:
            return dark();
    }
    QTROCKET_UNREACHABLE();
}

}  // namespace QtRocket::Gui

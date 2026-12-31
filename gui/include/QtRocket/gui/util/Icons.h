#pragma once

#include <array>
#include <utility>
#include <vector>

#include <QIcon>
#include <QPixmap>
#include <QRgb>
#include <QString>
#include <QStringList>

#include "QtRocket/gui/util/ThemeColors.h"

class QFont;

namespace QtRocket::Gui
{

/// OpenRocket's icons (Icons.java) that the GUI shows: the File and Edit actions (and the flight
/// configuration tab's Rename), the component tree's markers, the figure's tools, the simulations'
/// actions and warning levels (Milestone 4: SIM_RUN, SIM_PLOT, SIM_TABLE_EXPORT, FILE_IMPORT,
/// REFRESH, SET_AS_DEFAULT, WARNING_LOW/NORMAL/HIGH), the Design tab's of Milestone 5 (SAVE_DECAL,
/// EDIT_SCALE, the configuration dialog's MORE_OPTIONS, the decals' IMAGE_OPEN, IMAGE_EDIT and
/// IMAGE_NEW, HELP_LICENSE, the design view's SCREENSHOT and CONFIGURE_DISPLAY), Milestone 7's
/// Monte Carlo icon (SIM_DISPERSION, its ellipses and mean in their keys), Milestone 8's of the
/// File menu (FILE_EXPORT, the Export as menu's and its items', and FILE_PRINT, Print design
/// info's: the RockSim and SVG items take the generic FILE_IMPORT and FILE_EXPORT, the user's
/// decision, where Icons.java's ROCKSIM and EXPORT_SVG are the two programs' logos), Milestone 9's
/// HELP_BUG_REPORT, the window icon, the About and License dialogs' logo and the expression
/// builder's LEDs (ledPixmap(), raster). Each of the ids is one of OpenRocket's SVGs, in the
/// resources at :/icons/actions/ (lower-case names: Icons.java asks for cd-override.svg, the file
/// is CD-override.svg), drawn by an SvgIconEngine with the same colour mapping as Icons.java's
/// loadIcon()/loadSvgIcon(): black is OR.icons.default unless the icon names another key for it,
/// and the other placeholders are the keys Icons.java names. Two ids may draw one file in other
/// colours: IMAGE_OPEN is SAVE_DECAL's file-image.svg with its sun and mountain left as drawn, and
/// IMAGE_EDIT is EDIT_EDIT's square-pen.svg. OpenRocket's raster fallbacks (pix/icons/*.png) are
/// not needed: every SVG is there. Its raster-only icons of the simulations (the status icons, the
/// flight events' and the SIM_WARN events' images) are util/SimulationIcons.
///
/// Size: OpenRocket sizes an SVG icon to 1.25 times the font size (times 0.75 for the
/// "subcomponent" override markers); a QIcon has no size of its own, so whoever draws one picks
/// it (Qt's styles for menus and buttons, iconHeight() for the tree's markers).
class Icons
{
public:
    /// The icons, by Icons.java's names.
    enum class Id
    {
        FILE_NEW,
        FILE_OPEN,
        FILE_OPEN_RECENT,
        FILE_OPEN_EXAMPLE,
        FILE_SAVE,
        FILE_SAVE_AS,
        SAVE_DECAL,
        FILE_PRINT,
        FILE_IMPORT,
        FILE_EXPORT,
        SIM_TABLE_EXPORT,
        FILE_CLOSE,
        FILE_QUIT,
        EDIT_UNDO,
        EDIT_REDO,
        EDIT_EDIT,
        EDIT_RENAME,
        EDIT_CUT,
        EDIT_COPY,
        EDIT_PASTE,
        EDIT_DUPLICATE,
        EDIT_DELETE,
        EDIT_SCALE,
        MORE_OPTIONS,
        IMAGE_OPEN,
        IMAGE_EDIT,
        IMAGE_NEW,
        SIM_RUN,
        SIM_PLOT,
        SIM_DISPERSION,
        HELP_ABOUT,
        HELP_LICENSE,
        HELP_BUG_REPORT,
        ZOOM_IN,
        ZOOM_OUT,
        ZOOM_RESET,
        PAN_VIEW,
        RULER,
        SNAP_CLICK,
        SNAP,
        PREFERENCES,
        CONFIGURE,
        HELP,
        UP,
        DOWN,
        REFRESH,
        RESET,
        SET_AS_DEFAULT,
        WARNING_LOW,
        WARNING_NORMAL,
        WARNING_HIGH,
        MASS_OVERRIDE,
        MASS_OVERRIDE_SUBCOMPONENT,
        CG_OVERRIDE,
        CG_OVERRIDE_SUBCOMPONENT,
        CD_OVERRIDE,
        CD_OVERRIDE_SUBCOMPONENT,
        COMPONENT_HIDDEN,
        COMPONENT_SHOWING,
        COMPONENT_DISABLED,
        COMPONENT_ENABLED,
        LOCKED,
        UNLOCKED,
        SCREENSHOT,
        CONFIGURE_DISPLAY,
    };

    /// Every icon, in declaration order (Icons.java's order).
    static constexpr std::array kAllIds{
        Id::FILE_NEW,
        Id::FILE_OPEN,
        Id::FILE_OPEN_RECENT,
        Id::FILE_OPEN_EXAMPLE,
        Id::FILE_SAVE,
        Id::FILE_SAVE_AS,
        Id::SAVE_DECAL,
        Id::FILE_PRINT,
        Id::FILE_IMPORT,
        Id::FILE_EXPORT,
        Id::SIM_TABLE_EXPORT,
        Id::FILE_CLOSE,
        Id::FILE_QUIT,
        Id::EDIT_UNDO,
        Id::EDIT_REDO,
        Id::EDIT_EDIT,
        Id::EDIT_RENAME,
        Id::EDIT_CUT,
        Id::EDIT_COPY,
        Id::EDIT_PASTE,
        Id::EDIT_DUPLICATE,
        Id::EDIT_DELETE,
        Id::EDIT_SCALE,
        Id::MORE_OPTIONS,
        Id::IMAGE_OPEN,
        Id::IMAGE_EDIT,
        Id::IMAGE_NEW,
        Id::SIM_RUN,
        Id::SIM_PLOT,
        Id::SIM_DISPERSION,
        Id::HELP_ABOUT,
        Id::HELP_LICENSE,
        Id::HELP_BUG_REPORT,
        Id::ZOOM_IN,
        Id::ZOOM_OUT,
        Id::ZOOM_RESET,
        Id::PAN_VIEW,
        Id::RULER,
        Id::SNAP_CLICK,
        Id::SNAP,
        Id::PREFERENCES,
        Id::CONFIGURE,
        Id::HELP,
        Id::UP,
        Id::DOWN,
        Id::REFRESH,
        Id::RESET,
        Id::SET_AS_DEFAULT,
        Id::WARNING_LOW,
        Id::WARNING_NORMAL,
        Id::WARNING_HIGH,
        Id::MASS_OVERRIDE,
        Id::MASS_OVERRIDE_SUBCOMPONENT,
        Id::CG_OVERRIDE,
        Id::CG_OVERRIDE_SUBCOMPONENT,
        Id::CD_OVERRIDE,
        Id::CD_OVERRIDE_SUBCOMPONENT,
        Id::COMPONENT_HIDDEN,
        Id::COMPONENT_SHOWING,
        Id::COMPONENT_DISABLED,
        Id::COMPONENT_ENABLED,
        Id::LOCKED,
        Id::UNLOCKED,
        Id::SCREENSHOT,
        Id::CONFIGURE_DISPLAY,
    };

    Icons() = delete;

    /// The icon @p id, drawn in the application palette's colours at the time it is painted. A
    /// missing resource is reported as an error condition (Guard) and gives a null icon, as
    /// Icons.java reports it and returns null.
    [[nodiscard]] static QIcon icon(Id id);

    /// The resource of @p id, ":/icons/actions/<file>.svg".
    [[nodiscard]] static QString resourcePath(Id id);

    /// Icons.java's name of @p id ("FILE_NEW").
    [[nodiscard]] static QString name(Id id);

    /// Icons.java's colour map of @p id: each placeholder RGB of its SVG (0xRRGGBB; 0 is black)
    /// and the key whose colour stands in for it when it is drawn (SvgIconEngine).
    [[nodiscard]] static std::vector<std::pair<QRgb, ThemeColors::Key>> colorMap(Id id);

    /// Icons.java's scale multiplier of @p id: 0.75 for the *_SUBCOMPONENT markers, else 1.
    [[nodiscard]] static double scaleMultiplier(Id id);

    /// The height OpenRocket gives the icon @p id next to text in @p font: the font's pixel size
    /// times 1.25 (ICON_FONT_SIZE_MULTIPLIER) times scaleMultiplier(), rounded (the icons are
    /// square).
    [[nodiscard]] static int iconHeight(Id id, const QFont& font);

    /// The window icon: OpenRocket's icon-016, -048, -064 and -256.png (GUIUtil's application
    /// icons; GUIUtil also asks for an icon-032.png, which OpenRocket does not have).
    [[nodiscard]] static QIcon windowIcon();

    /// The resources of windowIcon(), ":/icons/app/icon-<size>.png", smallest first.
    [[nodiscard]] static QStringList windowIconResources();

    /// The logo of the About and License dialogs: OpenRocket's icon-128.png, 128 by 128 pixels
    /// (AboutDialog.java and LicenseDialog.java load pix/icon/icon-128.png). A missing resource
    /// is reported as an error condition (Guard) and gives a null pixmap, as Icons.java's
    /// loadImageIcon() reports it and returns null.
    [[nodiscard]] static QPixmap applicationLogo();

    /// The resource of applicationLogo(), ":/icons/app/icon-128.png".
    [[nodiscard]] static QString applicationLogoResource();

    /// The LEDs of the expression builder, which show whether a field is valid
    /// (ExpressionBuilderDialog.java:41-42: Icons.loadImageIcon() of OpenRocket's
    /// pix/spheres/green-16x16.png, "OK", and red-16x16.png, "Bad").
    enum class Led
    {
        /// green-16x16.png: the field is valid.
        GREEN,
        /// red-16x16.png: it is not.
        RED,
    };

    /// The LED @p led: OpenRocket's PNG of 16 by 16 pixels, drawn as it is in both themes. A
    /// missing resource is reported as an error condition (Guard) and gives a null pixmap, as
    /// applicationLogo().
    [[nodiscard]] static QPixmap ledPixmap(Led led);

    /// The resource of ledPixmap(), ":/icons/spheres/green-16x16.png" or
    /// ":/icons/spheres/red-16x16.png".
    [[nodiscard]] static QString ledResource(Led led);
};

}  // namespace QtRocket::Gui

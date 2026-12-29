#pragma once

#include <array>

#include <QString>

namespace QtRocket::Gui
{

/// The licence texts QtRocket ships, embedded in the program for the License dialog (Milestone 5;
/// OpenRocket's LicenseDialog.java links to the copies inside its jar), which shows them verbatim,
/// untranslated. They are compiled in from where they are in the repository
/// (gui/resources/CMakeLists.txt, through QT_RESOURCE_ALIAS), so a change of the file is a change
/// of the program's text.
class LicenseTexts
{
public:
    /// The texts.
    enum class Text
    {
        /// LICENSE: the GNU General Public License version 3, QtRocket's (and OpenRocket's)
        /// licence.
        QTROCKET_LICENSE,
        /// NOTICE: QtRocket's copyright, OpenRocket's, and the notices and licences of the
        /// third-party libraries, icons and data it contains.
        NOTICE,
        /// data/components/database/LICENSE: the Apache License 2.0 of the bundled component
        /// database (the openrocket-database).
        COMPONENT_DATABASE_LICENSE,
        /// data/fonts/dejavu/LICENSE: the licence of the DejaVu fonts of the printed pages (the
        /// Bitstream Vera and the Arev Fonts copyright), which the program contains too
        /// (print/PdfFonts).
        DEJAVU_FONTS_LICENSE,
    };

    /// Every text, in declaration order.
    static constexpr std::array kAllTexts{
        Text::QTROCKET_LICENSE,
        Text::NOTICE,
        Text::COMPONENT_DATABASE_LICENSE,
        Text::DEJAVU_FONTS_LICENSE,
    };

    LicenseTexts() = delete;

    /// The resource of @p text: ":/licenses/license.txt", ":/licenses/notice.txt",
    /// ":/licenses/openrocket-database-license.txt" or ":/licenses/dejavu-fonts-license.txt".
    [[nodiscard]] static QString resourcePath(Text text);

    /// The text @p text, decoded from UTF-8, its line ends as in the file ("\n"). A missing
    /// resource is reported as an error condition (Guard) and gives an empty string.
    [[nodiscard]] static QString text(Text text);
};

}  // namespace QtRocket::Gui

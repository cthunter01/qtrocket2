#include "QtRocket/gui/settings/PrintSettingsPreferences.h"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include <QLocale>
#include <QString>
#include <QtEnvironmentVariables>

#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/print/PaperSize.h"
#include "QtRocket/print/PrintSettings.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"

namespace QtRocket::Gui
{

namespace
{

/// System.getenv(@p name): nullopt when the variable is not set.
[[nodiscard]] std::optional<std::string> environmentVariable(const char* name)
{
    if (!qEnvironmentVariableIsSet(name))
    {
        return std::nullopt;
    }
    return QtStrings::toUtf8(qEnvironmentVariable(name));
}

/// The file's bytes, or nullopt when it cannot be read or is too large.
[[nodiscard]] std::optional<std::string> fileText(const std::string& path)
{
    const Result<std::vector<std::byte>> bytes =
        QtRocket::readFile(pathFromUtf8(path), PrintSettingsPreferences::kMaxPapersizeFileBytes);
    if (!bytes.has_value())
    {
        return std::nullopt;
    }
    return bytesToString(*bytes);
}

/// The country code of @p locale: two letters, or another code for a region ("001", the world),
/// which the core takes for no country; nullopt for a locale without a territory.
[[nodiscard]] std::optional<std::string> countryOf(const QLocale& locale)
{
    const QString code = QLocale::territoryToCode(locale.territory());
    if (code.isEmpty())
    {
        return std::nullopt;
    }
    return QtStrings::toUtf8(code);
}

}  // namespace

PrintSettingsPreferences::PaperEnvironment PrintSettingsPreferences::processEnvironment()
{
    return {.papersize     = environmentVariable("PAPERSIZE"),
            .paperconf     = environmentVariable("PAPERCONF"),
            .readFile      = fileText,
            .userCountry   = countryOf(QLocale::system()),
            .localeCountry = countryOf(QLocale())};
}

PaperSize PrintSettingsPreferences::defaultPaperSize(const PaperEnvironment& environment)
{
    // getDefault() reads the file only once PAPERSIZE has named no paper.
    std::optional<std::string> papersizeFileText;
    if (!paperSizeFromString(environment.papersize).has_value() && environment.readFile)
    {
        papersizeFileText = environment.readFile(papersizeFilePath(environment.paperconf));
    }
    return defaultPaperSizeFor(environment.papersize, papersizeFileText, environment.userCountry,
                               environment.localeCountry);
}

PrintSettings PrintSettingsPreferences::load(const Preferences& preferences,
                                             PaperSize          defaultPaperSize)
{
    return PrintSettings::fromPreferences(preferences, defaultPaperSize);
}

void PrintSettingsPreferences::store(Preferences& preferences, const PrintSettings& settings)
{
    settings.storeTo(preferences);
}

}  // namespace QtRocket::Gui

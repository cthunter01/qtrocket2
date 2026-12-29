// The stored print settings and the default paper size (settings/PrintSettingsPreferences,
// OpenRocket's PrintDialog.getPrintSettings() and setPrintSettings() and PaperSize.getDefault()).
// The core's PrintSettingsTests and PaperSizeTests hold the rules against Java; here is what the
// GUI gathers for them. Nothing is said of the machine's own environment.

#include "QtRocket/gui/settings/PrintSettingsPreferences.h"

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include <QByteArray>
#include <QLocale>
#include <QtEnvironmentVariables>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/preferences/PreferenceKeys.h"
#include "QtRocket/print/PaperOrientation.h"
#include "QtRocket/print/PaperSize.h"
#include "QtRocket/print/PrintSettings.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/FileIo.h"
#include "TestTempDir.h"

namespace QtRocket::Gui
{

namespace
{

using PrintSettingsPreferencesTest = Gui::Test::GuiTest;
using PaperEnvironment             = PrintSettingsPreferences::PaperEnvironment;
using Paths                        = std::vector<std::string>;

/// The papersize file of a made-up environment, and the paths it was asked for by.
struct PapersizeFile
{
    /// What reading it gives; nullopt for a file that cannot be read.
    std::optional<std::string> text;
    Paths                      paths;
};

/// An environment without variables or countries, whose every file is @p file.
[[nodiscard]] PaperEnvironment environmentOver(PapersizeFile& file)
{
    PaperEnvironment environment;
    environment.readFile = [&file](const std::string& path) {
        file.paths.push_back(path);
        return file.text;
    };
    return environment;
}

/// The default paper size where PAPERSIZE is @p papersize and the papersize file names A5, and
/// how often the file was read.
struct Decision
{
    PaperSize   size{PaperSize::A1};
    std::size_t reads{0};

    [[nodiscard]] bool operator==(const Decision&) const = default;
};

[[nodiscard]] Decision decisionOf(const std::optional<std::string>& papersize)
{
    PapersizeFile    file{.text = "a5\n", .paths = {}};
    PaperEnvironment environment = environmentOver(file);
    environment.papersize        = papersize;
    environment.userCountry      = "US";
    const PaperSize size         = PrintSettingsPreferences::defaultPaperSize(environment);
    return {.size = size, .reads = file.paths.size()};
}

/// The default paper size where the papersize file holds @p fileText (nullopt: it cannot be
/// read) and the user's country is Germany.
[[nodiscard]] PaperSize sizeOfFile(const std::optional<std::string>& fileText)
{
    PapersizeFile    file{.text = fileText, .paths = {}};
    PaperEnvironment environment = environmentOver(file);
    environment.userCountry      = "DE";
    return PrintSettingsPreferences::defaultPaperSize(environment);
}

/// The default paper size of the two countries alone.
[[nodiscard]] PaperSize sizeOfCountries(const std::optional<std::string>& userCountry,
                                        const std::optional<std::string>& localeCountry)
{
    PapersizeFile    file{.text = std::nullopt, .paths = {}};
    PaperEnvironment environment = environmentOver(file);
    environment.userCountry      = userCountry;
    environment.localeCountry    = localeCountry;
    return PrintSettingsPreferences::defaultPaperSize(environment);
}

/// The environment variable PAPERSIZE as the test found it, put back at its end.
class ScopedPapersizeVariable final
{
public:
    static constexpr const char* kName = "PAPERSIZE";

    ScopedPapersizeVariable()
      : m_value(qEnvironmentVariableIsSet(kName) ? std::optional<QByteArray>(qgetenv(kName))
                                                 : std::nullopt)
    {
    }
    ~ScopedPapersizeVariable()
    {
        if (m_value.has_value())
        {
            static_cast<void>(qputenv(kName, *m_value));
        }
        else
        {
            static_cast<void>(qunsetenv(kName));
        }
    }
    ScopedPapersizeVariable(const ScopedPapersizeVariable&)            = delete;
    ScopedPapersizeVariable& operator=(const ScopedPapersizeVariable&) = delete;
    ScopedPapersizeVariable(ScopedPapersizeVariable&&)                 = delete;
    ScopedPapersizeVariable& operator=(ScopedPapersizeVariable&&)      = delete;

private:
    std::optional<QByteArray> m_value;
};

/// The default QLocale is @p locale while it lives.
class ScopedDefaultLocale final
{
public:
    explicit ScopedDefaultLocale(const QLocale& locale) { QLocale::setDefault(locale); }
    ~ScopedDefaultLocale() { QLocale::setDefault(m_previous); }
    ScopedDefaultLocale(const ScopedDefaultLocale&)            = delete;
    ScopedDefaultLocale& operator=(const ScopedDefaultLocale&) = delete;
    ScopedDefaultLocale(ScopedDefaultLocale&&)                 = delete;
    ScopedDefaultLocale& operator=(ScopedDefaultLocale&&)      = delete;

private:
    QLocale m_previous;
};

TEST_F(PrintSettingsPreferencesTest, PapersizeNamesTheDefaultPaperAndNoFileIsRead)
{
    EXPECT_EQ(decisionOf("a4"), (Decision{.size = PaperSize::A4, .reads = 0}));
    EXPECT_EQ(decisionOf("Letter"), (Decision{.size = PaperSize::LETTER, .reads = 0}));
    EXPECT_EQ(decisionOf(" ansi b "), (Decision{.size = PaperSize::TABLOID, .reads = 0}));
}

TEST_F(PrintSettingsPreferencesTest, AnUnknownPapersizeLeavesTheChoiceToTheFile)
{
    EXPECT_EQ(decisionOf("b5"), (Decision{.size = PaperSize::A5, .reads = 1}));
    EXPECT_EQ(decisionOf(""), (Decision{.size = PaperSize::A5, .reads = 1}));
    EXPECT_EQ(decisionOf(std::nullopt), (Decision{.size = PaperSize::A5, .reads = 1}));
}

TEST_F(PrintSettingsPreferencesTest, PaperconfNamesTheFileElseItIsEtcPapersize)
{
    PapersizeFile    file{.text = "legal", .paths = {}};
    PaperEnvironment environment = environmentOver(file);
    EXPECT_EQ(PrintSettingsPreferences::defaultPaperSize(environment), PaperSize::LEGAL);
    EXPECT_EQ(file.paths, (Paths{"/etc/papersize"}));

    file.paths.clear();
    environment.paperconf = "/home/me/papersize";
    EXPECT_EQ(PrintSettingsPreferences::defaultPaperSize(environment), PaperSize::LEGAL);
    EXPECT_EQ(file.paths, (Paths{"/home/me/papersize"}));

    // Set and empty: a path of its own, not /etc/papersize.
    file.paths.clear();
    environment.paperconf = "";
    EXPECT_EQ(PrintSettingsPreferences::defaultPaperSize(environment), PaperSize::LEGAL);
    EXPECT_EQ(file.paths, (Paths{""}));
}

TEST_F(PrintSettingsPreferencesTest, AFileThatNamesNoPaperLeavesTheChoiceToTheCountry)
{
    EXPECT_EQ(sizeOfFile("# the printer's paper\n\n  letter\n"), PaperSize::LETTER);
    EXPECT_EQ(sizeOfFile("# only a comment\n\n   \n"), PaperSize::A4);
    EXPECT_EQ(sizeOfFile(""), PaperSize::A4);
    EXPECT_EQ(sizeOfFile("b5\nletter\n"), PaperSize::A4);
    EXPECT_EQ(sizeOfFile(std::nullopt), PaperSize::A4);
}

TEST_F(PrintSettingsPreferencesTest, TheCountriesDecideLast)
{
    EXPECT_EQ(sizeOfCountries("US", std::nullopt), PaperSize::LETTER);
    EXPECT_EQ(sizeOfCountries("DE", "US"), PaperSize::A4);
    EXPECT_EQ(sizeOfCountries(std::nullopt, "US"), PaperSize::LETTER);
    // What Qt gives for the world is no country.
    EXPECT_EQ(sizeOfCountries("001", "CA"), PaperSize::LETTER);
    EXPECT_EQ(sizeOfCountries(std::nullopt, std::nullopt), PaperSize::A4);
}

TEST_F(PrintSettingsPreferencesTest, AnEnvironmentWithoutAnythingGivesA4)
{
    EXPECT_EQ(PrintSettingsPreferences::defaultPaperSize({}), PaperSize::A4);
}

TEST_F(PrintSettingsPreferencesTest, LoadsTheDefaultsWhereNothingIsStored)
{
    const InMemoryPreferences preferences;
    EXPECT_EQ(PrintSettingsPreferences::load(preferences, PaperSize::LEGAL),
              PrintSettings(PaperSize::LEGAL));
}

TEST_F(PrintSettingsPreferencesTest, LoadsEachStoredValue)
{
    InMemoryPreferences preferences;
    PrintSettings       expected(PaperSize::A4);
    preferences.put(PreferenceKeys::kPrintTemplateFillColor, "255,0,0");
    expected.setTemplateFillColor(Color(255, 0, 0));
    EXPECT_EQ(PrintSettingsPreferences::load(preferences, PaperSize::A4), expected);
    preferences.put(PreferenceKeys::kPrintTemplateBorderColor, "0,0,255");
    expected.setTemplateBorderColor(Color(0, 0, 255));
    EXPECT_EQ(PrintSettingsPreferences::load(preferences, PaperSize::A4), expected);
    preferences.put(PreferenceKeys::kPrintPaperSize, "ANSI_D");
    expected.setPaperSize(PaperSize::ANSI_D);
    EXPECT_EQ(PrintSettingsPreferences::load(preferences, PaperSize::A4), expected);
    preferences.put(PreferenceKeys::kPrintPaperOrientation, "LANDSCAPE");
    expected.setPaperOrientation(PaperOrientation::LANDSCAPE);
    EXPECT_EQ(PrintSettingsPreferences::load(preferences, PaperSize::A4), expected);
}

TEST_F(PrintSettingsPreferencesTest, AnUnknownPaperIsTheDefaultOne)
{
    InMemoryPreferences preferences;
    preferences.put(PreferenceKeys::kPrintPaperSize, "B5");
    EXPECT_EQ(PrintSettingsPreferences::load(preferences, PaperSize::LETTER),
              PrintSettings(PaperSize::LETTER));
}

TEST_F(PrintSettingsPreferencesTest, StoresAllFourAndLoadsThemAgain)
{
    InMemoryPreferences preferences;
    PrintSettings       settings(PaperSize::TABLOID);
    settings.setTemplateFillColor(Color(1, 2, 3));
    settings.setTemplateBorderColor(Color(4, 5, 6, 7));
    settings.setPaperOrientation(PaperOrientation::LANDSCAPE);
    PrintSettingsPreferences::store(preferences, settings);
    EXPECT_EQ(preferences.get(PreferenceKeys::kPrintTemplateFillColor), "1,2,3");
    EXPECT_EQ(preferences.get(PreferenceKeys::kPrintTemplateBorderColor), "4,5,6");
    EXPECT_EQ(preferences.get(PreferenceKeys::kPrintPaperSize), "TABLOID");
    EXPECT_EQ(preferences.get(PreferenceKeys::kPrintPaperOrientation), "LANDSCAPE");
    // A stored colour has no alpha.
    settings.setTemplateBorderColor(Color(4, 5, 6));
    EXPECT_EQ(PrintSettingsPreferences::load(preferences, PaperSize::A4), settings);
}

TEST_F(PrintSettingsPreferencesTest, TheProcessReadsAFileAndNoneThatIsMissing)
{
    const QtRocket::Test::TempDir temp;
    const PaperEnvironment        process = PrintSettingsPreferences::processEnvironment();
    ASSERT_TRUE(static_cast<bool>(process.readFile));
    // A path is UTF-8: "papersize-" and an e with an acute accent.
    const std::filesystem::path file =
        temp.write(pathFromUtf8("papersize-\xC3\xA9"), "# mine\r\nA5\r\n");
    EXPECT_EQ(process.readFile(pathToUtf8(file)), "# mine\r\nA5\r\n");
    EXPECT_EQ(process.readFile(pathToUtf8(temp.resolve("missing"))), std::nullopt);
    EXPECT_EQ(process.readFile(pathToUtf8(temp.path())), std::nullopt);
    EXPECT_EQ(process.readFile(""), std::nullopt);

    const std::string largest(PrintSettingsPreferences::kMaxPapersizeFileBytes, '\n');
    EXPECT_EQ(process.readFile(pathToUtf8(temp.write("largest", largest))), largest);
    EXPECT_EQ(process.readFile(pathToUtf8(temp.write("too large", largest + "\n"))), std::nullopt);
}

TEST_F(PrintSettingsPreferencesTest, TheProcessesPapersizeIsItsEnvironmentVariable)
{
    const ScopedPapersizeVariable variable;
    ASSERT_TRUE(qunsetenv(ScopedPapersizeVariable::kName));
    EXPECT_EQ(PrintSettingsPreferences::processEnvironment().papersize, std::nullopt);
    ASSERT_TRUE(qputenv(ScopedPapersizeVariable::kName, "legal"));
    EXPECT_EQ(PrintSettingsPreferences::processEnvironment().papersize, "legal");
#ifndef _WIN32  // Windows has no variable that is set and empty
    ASSERT_TRUE(qputenv(ScopedPapersizeVariable::kName, ""));
    EXPECT_EQ(PrintSettingsPreferences::processEnvironment().papersize, "");
#endif
}

TEST_F(PrintSettingsPreferencesTest, TheLocaleCountryIsTheDefaultLocales)
{
    // The test program's default locale is en_US.
    EXPECT_EQ(PrintSettingsPreferences::processEnvironment().localeCountry, "US");
    {
        const ScopedDefaultLocale german(QLocale(QLocale::German, QLocale::Germany));
        EXPECT_EQ(PrintSettingsPreferences::processEnvironment().localeCountry, "DE");
    }
    {
        // A locale without a territory has no country.
        const ScopedDefaultLocale c(QLocale::c());
        EXPECT_EQ(PrintSettingsPreferences::processEnvironment().localeCountry, std::nullopt);
    }
    EXPECT_EQ(PrintSettingsPreferences::processEnvironment().localeCountry, "US");
}

}  // namespace

}  // namespace QtRocket::Gui

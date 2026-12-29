#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <string>

#include "QtRocket/print/PaperSize.h"
#include "QtRocket/print/PrintSettings.h"

namespace QtRocket
{
class Preferences;
}  // namespace QtRocket

namespace QtRocket::Gui
{

/// The stored print settings (OpenRocket's PrintDialog.getPrintSettings() and setPrintSettings(),
/// swing gui/dialogs/PrintDialog.java:502-527), and what the default paper size is decided from
/// (gui/print/PaperSize.getDefault(), PaperSize.java:58-95). The rules are the core's
/// (print/PrintSettings, print/PaperSize); this class gathers what the core leaves to the GUI:
/// the process's environment, the papersize file and the two countries.
///
/// The four keys are the core's: print.template.fillColor, print.template.borderColor,
/// print.paper.size and print.paper.orientation (preferences/PreferenceKeys.h).
///
/// Deviations from OpenRocket:
/// - PaperSize.getDefault() decides once per process and keeps the answer in a static; here each
///   caller of defaultPaperSize() asks anew, and no state is kept.
/// - The two countries are Qt's: the system locale's territory (for Java's user.country) and the
///   default QLocale's (for Locale.getDefault()). On Linux both read LC_ALL, LC_MESSAGES and LANG;
///   Qt also follows LANGUAGE, which Java does not. And in the locale C (or POSIX), or with none of
///   the variables set, Qt has no country, which gives A4, where Java takes it for en_US: Letter.
/// - A papersize file of more than kMaxPapersizeFileBytes bytes is as one that cannot be read.
class PrintSettingsPreferences final
{
public:
    /// What the papersize file may hold, in bytes: it holds one name and some comments.
    static constexpr std::size_t kMaxPapersizeFileBytes = std::size_t{64} * 1024;

    /// What the default paper size is decided from.
    struct PaperEnvironment
    {
        /// The environment variable PAPERSIZE, a paper's name; nullopt when it is not set.
        std::optional<std::string> papersize = std::nullopt;
        /// The environment variable PAPERCONF, the papersize file's path; nullopt when it is not
        /// set, and an empty text (a path nothing can be read from) when it is set empty.
        std::optional<std::string> paperconf = std::nullopt;
        /// The bytes of the file at a UTF-8 path, or nullopt when it cannot be read. Without a
        /// function no file is read.
        std::function<std::optional<std::string>(const std::string& path)> readFile = nullptr;
        /// The country of the user's locale (Java's system property user.country); nullopt when
        /// it has none.
        std::optional<std::string> userCountry = std::nullopt;
        /// The country of the default locale (Java's Locale.getDefault()); nullopt when it has
        /// none.
        std::optional<std::string> localeCountry = std::nullopt;
    };

    PrintSettingsPreferences() = delete;

    /// This process's: its environment variables, the file system and its locales.
    [[nodiscard]] static PaperEnvironment processEnvironment();

    /// The default paper size of @p environment, decided in Java's order: the paper PAPERSIZE
    /// names, else the one the papersize file names (PAPERCONF's, or /etc/papersize; read only
    /// when PAPERSIZE names no paper), else that of the user's country, else that of the default
    /// locale's, else A4 (the core's defaultPaperSizeFor()).
    [[nodiscard]] static PaperSize defaultPaperSize(const PaperEnvironment& environment);

    /// getPrintSettings(): the settings stored in @p preferences; one that is not stored, or not
    /// readable, is the default (PrintSettings), the paper @p defaultPaperSize.
    [[nodiscard]] static PrintSettings load(const Preferences& preferences,
                                            PaperSize          defaultPaperSize);

    /// setPrintSettings(): stores all four settings. A colour is stored without its alpha, as in
    /// OpenRocket.
    static void store(Preferences& preferences, const PrintSettings& settings);
};

}  // namespace QtRocket::Gui

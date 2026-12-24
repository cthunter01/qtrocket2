#pragma once

#include <array>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "QtRocket/print/PageSize.h"

namespace QtRocket
{

/// The paper sizes a design can be printed on (OpenRocket's Swing gui/print/PaperSize), in the
/// order of the print settings' combo box.
///
/// Java's enum methods are free functions here: paperSizeName() is Enum.name(), displayName()
/// toString(), paperPageSize() getSize(), paperSizeFromString() getSizeFromString(),
/// defaultPaperSizeForCountry() getDefaultForCountry(), and defaultPaperSizeFor() the decision
/// of getDefault(). getDefault() itself reads the process's environment, the file /etc/papersize
/// (or $PAPERCONF) and the JVM's country, and caches its answer in a static: QtRocket's core reads
/// none of them and keeps no state; the GUI gathers the four inputs and calls
/// defaultPaperSizeFor(), whose answer depends on them alone.
enum class PaperSize
{
    A1,
    A2,
    A3,
    A4,
    A5,
    ANSI_D,
    ANSI_C,
    TABLOID,
    LEGAL,
    LETTER,
};

/// Every size, in declaration order (PaperSize.values()).
inline constexpr std::array<PaperSize, 10> kAllPaperSizes{
    PaperSize::A1,     PaperSize::A2,     PaperSize::A3,      PaperSize::A4,    PaperSize::A5,
    PaperSize::ANSI_D, PaperSize::ANSI_C, PaperSize::TABLOID, PaperSize::LEGAL, PaperSize::LETTER};

/// The default paper size's file when $PAPERCONF is not set (PaperSize.getDefaultFromEtcPapersize).
inline constexpr std::string_view kEtcPapersizePath = "/etc/papersize";

/// Java's Enum.name(): "A1" ... "A5", "ANSI_D", "ANSI_C", "TABLOID", "LEGAL" or "LETTER", the text
/// the preference print.paper.size stores.
[[nodiscard]] std::string_view paperSizeName(PaperSize size) noexcept;

/// The size by its Enum.name() (exactly, as Enum.valueOf), or nullopt.
[[nodiscard]] std::optional<PaperSize> paperSizeFromName(std::string_view name) noexcept;

/// Java's toString(), the name the print settings show: "A1" ... "A5", "ANSI D", "ANSI C",
/// "Tabloid (ANSI B)", "Legal" or "Letter (ANSI A)". English literals without a key in
/// OpenRocket's messages.properties (the GUI translates them with tr()).
[[nodiscard]] std::string_view displayName(PaperSize size) noexcept;

/// The other names paperSizeFromString() knows the size by: "Tabloid" and "ANSI B" for TABLOID,
/// "Letter" and "ANSI A" for LETTER, none for the others.
[[nodiscard]] std::span<const std::string_view> alternativeNames(PaperSize size) noexcept;

/// The portrait page in points (getSize(): iText's PageSize constants, and 22 x 34 and 17 x 22
/// inches for ANSI D and C): A1 1684 x 2384, A2 1191 x 1684, A3 842 x 1191, A4 595 x 842, A5 420
/// x 595, ANSI D 1584 x 2448, ANSI C 1224 x 1584, Tabloid 792 x 1224, Legal 612 x 1008, Letter
/// 612 x 792.
[[nodiscard]] PageSize paperPageSize(PaperSize size) noexcept;

/// getSizeFromString(): the size whose displayName() or one of whose alternativeNames() equals
/// @p text trimmed as String.trim() trims (characters at or below U+0020 at either end), ignoring
/// case as String.equalsIgnoreCase does (Strings::javaEqualsIgnoreCase: "ANSI B" with a long s,
/// U+017F, for its S is ANSI B); nullopt for nullopt (Java's null) or anything else. The constant
/// names ("ANSI_D") are not among the names.
[[nodiscard]] std::optional<PaperSize> paperSizeFromString(std::optional<std::string_view> text);

/// getDefaultForCountry(): for a two-letter country code (exactly two ASCII letters, either case)
/// LETTER when it is one of BZ, CA, CL, CO, CR, SV, GT, MX, NI, PA, PH, PR, US and VE, else A4;
/// nullopt for nullopt or anything that is not two ASCII letters ("FIN", "US\n", " US").
[[nodiscard]] std::optional<PaperSize> defaultPaperSizeForCountry(
    std::optional<std::string_view> country) noexcept;

/// The file getDefaultFromEtcPapersize() reads: @p paperconf, the value of the environment
/// variable PAPERCONF (nullopt when it is not set), or kEtcPapersizePath. An empty value is a file
/// name too (which no reader opens), as in Java.
[[nodiscard]] std::string papersizeFilePath(std::optional<std::string_view> paperconf);

/// What getDefaultFromEtcPapersize() makes of the file's text: @p fileText as Java's UTF-8
/// decoder reads it (Strings::toValidUtf8: a malformed byte is U+FFFD), split into lines as
/// BufferedReader.readLine() splits ("\n", "\r" or "\r\n"); the first line that does not match
/// "^\\s*(#.*|$)" (blank, or a comment: Java regex white space, then '#' and characters none of
/// which is a line terminator, so a comment holding U+0085, U+2028 or U+2029 is not one) is given
/// to paperSizeFromString(). nullopt when there is no such line, or for nullopt @p fileText (the
/// file could not be read).
[[nodiscard]] std::optional<PaperSize> paperSizeFromPapersizeFile(
    std::optional<std::string_view> fileText);

/// The default paper size, decided as PaperSize.getDefault() decides, from inputs the GUI gathers:
/// the size named by @p environmentText (the value of the environment variable PAPERSIZE, nullopt
/// when it is not set; paperSizeFromString()), else the one of @p papersizeFileText (the text of
/// papersizeFilePath(), nullopt when it cannot be read; paperSizeFromPapersizeFile()), else the
/// default of @p userCountry (Java's system property user.country, nullopt when it is not set),
/// else that of @p localeCountry (the default locale's country, empty when it has none;
/// defaultPaperSizeForCountry()), else A4.
[[nodiscard]] PaperSize defaultPaperSizeFor(std::optional<std::string_view> environmentText,
                                            std::optional<std::string_view> papersizeFileText,
                                            std::optional<std::string_view> userCountry,
                                            std::optional<std::string_view> localeCountry);

}  // namespace QtRocket

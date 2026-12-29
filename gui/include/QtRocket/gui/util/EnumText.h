#pragma once

#include <concepts>
#include <string_view>
#include <type_traits>

#include <QString>

#include "QtRocket/print/PaperOrientation.h"
#include "QtRocket/print/PaperSize.h"
#include "QtRocket/print/PrintableKind.h"

namespace QtRocket
{
class CADataType;
class FlightDataType;
}  // namespace QtRocket

/// The text a core enum shows in the GUI. Each enum of the core that OpenRocket shows by a
/// translated name has two functions found by argument-dependent lookup: displayKey(value), the
/// key of OpenRocket's messages.properties ("MassComponent.Altimeter"), and displayName(value),
/// its English text ("Altimeter"). Java shows trans.get(key); the GUI shows
/// QCoreApplication::translate(kEnumTextContext, <English text>, <key>): the English text when no
/// translator knows it, as tr() of the English text does for the GUI's own strings, with the key
/// as the disambiguation (two enums may share an English text, "None" or "Fixed", that another
/// language translates apart).
namespace QtRocket::Gui
{

/// The translation context of every enum text.
inline constexpr const char* kEnumTextContext = "EnumText";

/// An enum the GUI can show: displayKey() and displayName() exist for it.
template <class Enum>
concept DisplayedEnum = std::is_enum_v<Enum> && requires(Enum value) {
    { displayKey(value) } -> std::convertible_to<std::string_view>;
    { displayName(value) } -> std::convertible_to<std::string_view>;
};

/// QCoreApplication::translate(kEnumTextContext, @p englishText, @p key), both texts UTF-8.
[[nodiscard]] QString translatedEnumText(std::string_view key, std::string_view englishText);

/// The text of @p value: its displayName() through the application's translators, with its
/// displayKey().
template <DisplayedEnum Enum>
[[nodiscard]] QString enumText(Enum value)
{
    return translatedEnumText(displayKey(value), displayName(value));
}

/// The name of @p type as the GUI shows it (OpenRocket: FlightDataType.toString(), its name, which
/// is trans.get() of its key for a built-in type): a built-in type's English name (getName())
/// through the application's translators with its key (getDisplayKey()) as an enum's text is
/// translated, and the name as it was given of any other type (a custom expression's, a
/// simulation extension's, a type a design file named), which no translator knows.
[[nodiscard]] QString flightDataTypeText(const FlightDataType& type);

/// The name of the component analysis' data type @p type as OpenRocket's CADataType.getName() and
/// toString() give it (its messages.properties text, translated when the class is loaded): the
/// English name (getName(), with its HTML: "<html>Total C<sub>D</sub>") through the
/// application's translators with its key (getDisplayKey()) as an enum's text is translated; CNa's,
/// which has no key (Java's literal), as it is. Where Java removes the HTML (the plot's combo
/// boxes, labels and legends, the CSV), the caller removes it (Strings::removeHtmlTags()).
[[nodiscard]] QString caDataTypeText(const CADataType& type);

/// The description of @p kind that the print dialog's tree shows (OpenRocketPrintable.
/// getDescription()): its English text (englishDescription()) through the application's
/// translators with its key (descriptionKey()) as an enum's text is translated.
[[nodiscard]] QString printableKindText(PrintableKind kind);

/// The name of @p size that the print settings show (PaperSize.toString(): "A4", "Letter (ANSI
/// A)"): the core's displayName(), an English literal in Java without a key, through the
/// application's translators with an empty key.
[[nodiscard]] QString paperSizeText(PaperSize size);

/// The name of @p orientation that the print settings show (PaperOrientation.toString():
/// "Portrait", "Landscape"), translated as paperSizeText() is.
[[nodiscard]] QString paperOrientationText(PaperOrientation orientation);

}  // namespace QtRocket::Gui

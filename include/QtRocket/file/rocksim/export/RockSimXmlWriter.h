#pragma once

#include <concepts>
#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace QtRocket
{

// The defect RockSimXmlWriter's one deviation from JAXB's text fixes, by its marker until it has a
// number (the marker stays on one line):
// clang-format off
// OpenRocket bug (to be numbered): A character XML 1.0 forbids in a name makes an export no reader opens
// clang-format on

/// The text writer of the RockSim export: what JAXB's marshaller writes for RockSimSaver
/// (RockSimSaver.java:48-64, marshalToRockSim(): JAXB_FRAGMENT and JAXB_FORMATTED_OUTPUT), by
/// hand. The export's data transfer objects hold elements only (no attribute, no mixed content),
/// so the writer knows three things: an element with children, an element with a text and an
/// empty element.
///
/// The layout, byte for byte JAXB's (the goldens' text-rules/hand-made.rkt and texts.rkt, which
/// RockSimXmlWriterTests writes call by call):
/// - no XML declaration and no byte order mark; UTF-8;
/// - one element per line, four blanks per level (kIndent), a line feed between two lines on
///   every platform, and nothing after the last tag: the text does not end with a line feed;
/// - startElement() and endElement() with nothing between them are `<Name/>` (an empty wrapper:
///   `<AttachedParts/>`); with something between them the end tag has a line of its own;
/// - element() is one line, `<Name>text</Name>`, and an empty text `<Name></Name>` (JAXB writes
///   an empty String so; a null String is no element at all: the caller writes nothing).
///
/// Texts: a text goes through OrkWriter::sanitizeText(), which makes a byte sequence that is not
/// well-formed UTF-8 U+FFFD and drops the characters XML 1.0 forbids in a document (a character
/// below U+0020 other than tab, line feed and carriage return, U+FFFE and U+FFFF), counted in
/// droppedCharacters(). Then `&` is written as `&amp;`, `<` as `&lt;`, `>` as `&gt;` and a
/// carriage return as `&#13;`, as JAXB's escape handler writes them in an element's text; quotes,
/// a tab, a line feed (so a text of several lines has continuation lines without indentation)
/// and blanks stay, and so does every other character, U+007F and U+0085 among them.
///
/// Deviation from OpenRocket (the defect named above this comment): JAXB writes a forbidden
/// character as it is, and no XML reader opens the file. QtRocket drops it; the saver gives one
/// warning for an export that dropped anything.
///
/// Numbers: a double is what JAXB's DatatypeConverter prints for an xsd:double, Java's
/// Double.toString() (Strings::javaDoubleToString(): "0.0", "-0.0", "1.0E-4", "1.0E7") with
/// "INF" and "-INF" where Java says "Infinity" and "-Infinity", and "NaN". RockSim's elements are
/// numbers, so a NaN or an infinity is a text no reader takes for one (OpenRocket's own import
/// warns of INF): wroteNonFinite() tells the saver, which warns. An int is its decimal digits.
/// The lists of numbers, the wind tables and a fin's PointList, are texts to this writer, as they
/// are Strings to JAXB: whoever makes one tells the writer its numbers (noteNumbers()).
class RockSimXmlWriter final
{
public:
    /// One level of indentation (JAXB's formatted output).
    static constexpr std::string_view kIndent = "    ";

    RockSimXmlWriter() = default;

    /// Opens the element @p name on a line of its own: `<Name>`, one level deeper for what
    /// follows. An element name is written as it is (the export's are constants).
    void startElement(std::string_view name);

    /// Closes the element startElement() opened last: `<Name/>` when nothing was written in
    /// it, otherwise `</Name>` on a line of its own. A BugError without an open element.
    void endElement();

    /// One line `<Name>text</Name>`, the text sanitized and escaped as the class comment says;
    /// `<Name></Name>` for an empty text.
    void element(std::string_view name, std::string_view text);

    /// One line `<Name>number</Name>`: Double.toString() with INF and -INF for the infinities.
    void element(std::string_view name, double value);

    /// One line `<Name>digits</Name>` (a Java int).
    void element(std::string_view name, int value);

    /// Not written as a double: a float would print with Double.toString() of the widened value
    /// where Java prints Float.toString(). No data transfer object of the export holds a float.
    void element(std::string_view name, float value) = delete;

    /// Only an int is a Java int: a bool, a character or a wider or unsigned integer is
    /// converted by the caller, who knows what the element means (RockSim's flags are 0 and 1).
    template <std::integral T>
        requires(!std::same_as<T, int>)
    void element(std::string_view name, T value) = delete;

    /// Takes note of the numbers @p values, which a text written with element() holds (a list of
    /// numbers, made by its owner with Strings::javaDoubleToString(), as Java's StringBuilder
    /// makes it: an infinity in it is "Infinity", not INF): wroteNonFinite() is true from now on
    /// when one of them is NaN or an infinity. Nothing is written.
    void noteNumbers(std::span<const double> values) noexcept;

    /// The text written so far, without a final line feed.
    [[nodiscard]] const std::string& text() const noexcept { return m_text; }

    /// How many elements are open.
    [[nodiscard]] std::size_t depth() const noexcept { return m_open.size(); }

    /// How many characters the texts have lost because XML 1.0 forbids them.
    [[nodiscard]] std::size_t droppedCharacters() const noexcept { return m_dropped; }

    /// Whether a double written so far, by element() or in a text whose numbers noteNumbers() was
    /// told, was NaN or an infinity.
    [[nodiscard]] bool wroteNonFinite() const noexcept { return m_wroteNonFinite; }

private:
    /// Starts a line at the current level: a line feed unless it is the first line, then the
    /// indentation.
    void beginLine();

    /// beginLine(), then `<name>text</name>` of a text that is already escaped.
    void elementText(std::string_view name, std::string_view text);

    std::string              m_text;
    std::vector<std::string> m_open;
    std::size_t              m_dropped{0};
    bool                     m_startTagIsLast{false};
    bool                     m_wroteNonFinite{false};
};

}  // namespace QtRocket

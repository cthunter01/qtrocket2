#pragma once

// What the tests of the RockSim export's data transfer objects share: a part's, a stage's and a
// design's text as RockSimXmlWriter writes it, the elements of such a text read back by their names
// (the text is JAXB's formatted output: an element with a text on a line of its own), and the base
// part of any component. Test-only, header-only.

#include <cstddef>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/file/rocksim/export/BasePartDto.h"
#include "QtRocket/file/rocksim/export/RockSimExportContext.h"
#include "QtRocket/file/rocksim/export/RockSimXmlWriter.h"
#include "QtRocket/file/rocksim/export/RocketDesignDto.h"
#include "QtRocket/file/rocksim/export/StageDto.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Strings.h"

namespace QtRocket::Test
{

/// BasePartDto alone, of any component: the 21 fields of a part, written as the element <Part>.
/// The export itself makes a base part only as the base of a nose cone, a transition or a body
/// tube, none of which can be placed TOP, BOTTOM, MIDDLE or ABSOLUTE or be anything but an
/// external, symmetric component: the rules of the other kinds are tested through this one.
class TestPartDto final : public BasePartDto
{
public:
    /// A part with Java's defaults.
    explicit TestPartDto(RockSimExportContext& context) : BasePartDto(context) { }

    /// The base part of @p component.
    TestPartDto(const RocketComponent& component, RockSimExportContext& context)
      : BasePartDto(component, context)
    {
    }

protected:
    [[nodiscard]] std::string_view elementName() const noexcept override { return "Part"; }
};

/// The text @p part writes: its element, without a final line feed.
[[nodiscard]] inline std::string rktTextOf(const BasePartDto& part)
{
    RockSimXmlWriter writer;
    part.write(writer);
    return writer.text();
}

/// The text of the base part of @p component, made with a context of its own (serial number 1).
[[nodiscard]] inline std::string rktBasePartTextOf(const RocketComponent& component)
{
    RockSimExportContext context;
    return rktTextOf(TestPartDto(component, context));
}

/// The text @p stage writes into the element <Stage3Parts>.
[[nodiscard]] inline std::string rktStageTextOf(const StageDto& stage)
{
    RockSimXmlWriter writer;
    writer.startElement("Stage3Parts");
    stage.write(writer);
    writer.endElement();
    return writer.text();
}

/// The text of the design @p design, as the content of the element <RocketDesign>.
[[nodiscard]] inline std::string rktDesignTextOf(const RocketDesignDto& design)
{
    RockSimXmlWriter writer;
    writer.startElement("RocketDesign");
    design.write(writer);
    writer.endElement();
    return writer.text();
}

/// The lines of @p xml, without their indentation.
[[nodiscard]] inline std::vector<std::string_view> rktLinesOf(std::string_view xml)
{
    std::vector<std::string_view> lines;
    while (!xml.empty())
    {
        const std::size_t end  = xml.find('\n');
        std::string_view  line = xml.substr(0, end);
        xml.remove_prefix(end == std::string_view::npos ? xml.size() : end + 1);
        const std::size_t indentation = line.find_first_not_of(' ');
        line.remove_prefix(indentation == std::string_view::npos ? line.size() : indentation);
        lines.push_back(line);
    }
    return lines;
}

/// The texts of the elements @p name of @p xml that hold a text ("<Name>text</Name>" on a line),
/// in their order and as they are written (a reference stays one).
[[nodiscard]] inline std::vector<std::string> rktElementTexts(std::string_view xml,
                                                              std::string_view name)
{
    const std::string        open  = "<" + std::string{name} + ">";
    const std::string        close = "</" + std::string{name} + ">";
    std::vector<std::string> texts;
    for (std::string_view line : rktLinesOf(xml))
    {
        if (line.size() >= open.size() + close.size() && line.starts_with(open) &&
            line.ends_with(close))
        {
            line.remove_prefix(open.size());
            line.remove_suffix(close.size());
            texts.emplace_back(line);
        }
    }
    return texts;
}

/// The text of the first element @p name of @p xml that holds one, or nullopt when there is none.
[[nodiscard]] inline std::optional<std::string> rktElementText(std::string_view xml,
                                                               std::string_view name)
{
    std::vector<std::string> texts = rktElementTexts(xml, name);
    if (texts.empty())
    {
        return std::nullopt;
    }
    return std::move(texts.front());
}

/// The number of the first element @p name of @p xml (Double.parseDouble() of its text), or NaN
/// after reporting that there is no such element or that its text is no number.
[[nodiscard]] inline double rktElementNumber(std::string_view xml, std::string_view name)
{
    const std::optional<std::string> text = rktElementText(xml, name);
    if (!text.has_value())
    {
        ADD_FAILURE() << "no element " << name << " in\n" << xml;
        return std::numeric_limits<double>::quiet_NaN();
    }
    const std::optional<double> number = Strings::javaParseDouble(*text);
    if (!number.has_value())
    {
        ADD_FAILURE() << "the text of " << name << " is no number: " << *text;
        return std::numeric_limits<double>::quiet_NaN();
    }
    return *number;
}

/// The texts of the first elements of the names @p names of @p xml, in the order of @p names ("-"
/// for a name without an element that holds a text).
[[nodiscard]] inline std::vector<std::string> rktTextsOfElements(
    std::string_view xml, const std::vector<std::string>& names)
{
    std::vector<std::string> texts;
    texts.reserve(names.size());
    for (const std::string& name : names)
    {
        texts.push_back(rktElementText(xml, name).value_or("-"));
    }
    return texts;
}

/// The names of the elements directly inside the outermost element of @p xml, in their order:
/// the fields of a part, without those of the parts attached to it.
[[nodiscard]] inline std::vector<std::string> rktFieldNames(std::string_view xml)
{
    std::vector<std::string> names;
    int                      depth = 0;
    for (const std::string_view line : rktLinesOf(xml))
    {
        if (line.starts_with("</"))
        {
            --depth;
            continue;
        }
        if (!line.starts_with('<'))
        {
            continue;
        }
        const std::size_t end = line.find_first_of("/>");
        if (depth == 1)
        {
            names.emplace_back(line.substr(1, end == std::string_view::npos ? end : end - 1));
        }
        // An element that stays open: neither "<A/>" nor "<A>text</A>".
        if (!line.ends_with("/>") && !line.contains("</"))
        {
            ++depth;
        }
    }
    return names;
}

}  // namespace QtRocket::Test

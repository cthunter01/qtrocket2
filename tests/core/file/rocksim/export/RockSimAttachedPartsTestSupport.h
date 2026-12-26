#pragma once

// What the tests of the RockSim export's attached parts share (the inner tubes and clusters, the
// rings and couplers, the launch lugs, the mass objects, the recovery devices and the fins): a
// design of a nose cone and a body tube to attach them to, its export and what the import makes
// of it, and a part of an export's text found by its name. Test-only, header-only.

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/file/rocksim/export/RockSimSaver.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/TransitionShape.h"
#include "QtRocket/util/Error.h"
#include "file/openrocket/HandlerTestSupport.h"
#include "file/rocksim/export/RockSimExportTestSupport.h"
#include "goldens/GoldenRockSim.h"

namespace QtRocket::Test
{

/// A design of the rocket "Test rocket" with one stage, "Stage", which holds the nose cone "Nose",
/// 100 mm long, and after it the body tube "Tube": 300 mm long, 25 mm in outer radius, with a
/// wall of 1 mm. The tube's front is 100 mm from the tip of the nose, so a place in the tube and
/// an absolute one differ. Its events are enabled, as a design's are.
[[nodiscard]] inline std::unique_ptr<OpenRocketDocument> rktDocumentOfATube()
{
    auto rocket = std::make_unique<Rocket>();
    rocket->setName("Test rocket");
    AxialStage& stage = rocket->addChild(std::make_unique<AxialStage>());
    stage.setName("Stage");
    stage.addChild(std::make_unique<NoseCone>(TransitionShape::OGIVE, 0.1, 0.025)).setName("Nose");
    stage.addChild(std::make_unique<BodyTube>(0.3, 0.025, 0.001)).setName("Tube");
    rocket->enableEvents();
    return OpenRocketDocumentFactory::createDocumentFromRocket(std::move(rocket));
}

/// The body tube of rktDocumentOfATube()'s design.
[[nodiscard]] inline BodyTube& rktTubeOf(OpenRocketDocument& document)
{
    return dynamic_cast<BodyTube&>(document.getRocket().getChild(0).getChild(1));
}

/// Adds a new @p C named @p name to @p parent and returns it. The name is a string_view: with a
/// `const std::string&` GCC's -Wdangling-reference takes the result, bound to a reference, for a
/// reference into the temporary string of a literal.
template <class C>
C& rktAddNamed(RocketComponent& parent, std::string_view name)
{
    C& child = parent.addChild(std::make_unique<C>());
    child.setName(name);
    return child;
}

/// What an export gave: its text and its warnings, or the message of its error.
struct RktExport
{
    std::string              text;
    std::vector<std::string> warnings;
    std::string              error;
};

/// RockSimSaver::marshalToRockSim() of @p document.
[[nodiscard]] inline RktExport rktExportOf(const OpenRocketDocument& document)
{
    WarningSet          warnings;
    Result<std::string> text = RockSimSaver::marshalToRockSim(document, warnings);
    RktExport           exported;
    exported.warnings = warningTexts(warnings);
    if (!text)
    {
        exported.error = text.error().toString();
        return exported;
    }
    exported.text = std::move(*text);
    return exported;
}

/// What QtRocket's RockSim import makes of the export @p text, imported as a .rkt file is
/// (GoldenRockSim.h's importRockSimBytes()).
[[nodiscard]] inline Result<ImportedRockSim> rktReimport(std::string_view text)
{
    std::vector<std::byte> bytes;
    bytes.reserve(text.size());
    for (const char c : text)
    {
        bytes.push_back(static_cast<std::byte>(c));
    }
    return importRockSimBytes(std::move(bytes));
}

/// The first component named @p name of the tree of @p root, in tree order (@p root first), or
/// null.
[[nodiscard]] inline const RocketComponent* rktComponentNamed(const RocketComponent& root,
                                                              std::string_view       name)
{
    if (root.getName() == name)
    {
        return &root;
    }
    for (const RocketComponent* const child : root.getChildren())
    {
        if (const RocketComponent* const found = rktComponentNamed(*child, name))
        {
            return found;
        }
    }
    return nullptr;
}

/// The lines of @p xml with their indentation, in their order.
[[nodiscard]] inline std::vector<std::string_view> rktIndentedLinesOf(std::string_view xml)
{
    std::vector<std::string_view> lines;
    while (!xml.empty())
    {
        const std::size_t end = xml.find('\n');
        lines.push_back(xml.substr(0, end));
        xml.remove_prefix(end == std::string_view::npos ? xml.size() : end + 1);
    }
    return lines;
}

/// The number of spaces @p line begins with.
[[nodiscard]] inline std::size_t rktIndentationOf(std::string_view line)
{
    const std::size_t indentation = line.find_first_not_of(' ');
    return indentation == std::string_view::npos ? line.size() : indentation;
}

/// The lines @p first to @p last of @p lines, joined by line feeds.
[[nodiscard]] inline std::string rktJoinedLines(const std::vector<std::string_view>& lines,
                                                std::size_t first, std::size_t last)
{
    std::string text;
    for (std::size_t i = first; i <= last && i < lines.size(); ++i)
    {
        if (i > first)
        {
            text += '\n';
        }
        text += lines[i];
    }
    return text;
}

/// The elements named @p elementName of @p xml that hold other elements (parts: "<BodyTube>" on
/// a line of its own to its "</BodyTube>"), each as its whole text with what is nested in it, in
/// the order they begin.
[[nodiscard]] inline std::vector<std::string> rktElementsNamed(std::string_view xml,
                                                               std::string_view elementName)
{
    const std::vector<std::string_view> lines = rktIndentedLinesOf(xml);
    const std::string                   open  = "<" + std::string{elementName} + ">";
    const std::string                   close = "</" + std::string{elementName} + ">";
    std::vector<std::string>            elements;
    for (std::size_t i = 0; i < lines.size(); ++i)
    {
        const std::size_t indentation = rktIndentationOf(lines[i]);
        if (lines[i].substr(indentation) != open)
        {
            continue;
        }
        for (std::size_t j = i + 1; j < lines.size(); ++j)
        {
            if (rktIndentationOf(lines[j]) == indentation && lines[j].substr(indentation) == close)
            {
                elements.push_back(rktJoinedLines(lines, i, j));
                break;
            }
        }
    }
    return elements;
}

/// The part named @p name of the export @p xml: the text of the first element whose own field
/// <Name> holds @p name, with what is attached to it; "" when there is none.
[[nodiscard]] inline std::string rktPartNamed(std::string_view xml, std::string_view name)
{
    const std::vector<std::string_view> lines    = rktIndentedLinesOf(xml);
    const std::string                   nameLine = "<Name>" + std::string{name} + "</Name>";
    for (std::size_t i = 0; i < lines.size(); ++i)
    {
        const std::size_t indentation = rktIndentationOf(lines[i]);
        if (lines[i].substr(indentation) != nameLine || indentation < 4)
        {
            continue;
        }
        // The part's own lines are indented by four spaces less than its fields.
        std::size_t first = i;
        while (first > 0 && rktIndentationOf(lines[first]) != indentation - 4)
        {
            --first;
        }
        std::size_t last = i;
        while (last + 1 < lines.size() && rktIndentationOf(lines[last]) != indentation - 4)
        {
            ++last;
        }
        return rktJoinedLines(lines, first, last);
    }
    return {};
}

/// The names of the parts of the export @p xml, in the order they are written: the texts of its
/// elements <Name> after the first, which is the design's own.
[[nodiscard]] inline std::vector<std::string> rktPartNames(std::string_view xml)
{
    std::vector<std::string> names = rktElementTexts(xml, "Name");
    if (!names.empty())
    {
        names.erase(names.begin());
    }
    return names;
}

}  // namespace QtRocket::Test

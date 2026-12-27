#include "dialogs/SvgOptionsDialogPins.h"

#include <cstddef>
#include <expected>
#include <filesystem>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>  // IWYU pragma: keep (Result<nlohmann::json> needs the complete type)
#include <nlohmann/json_fwd.hpp>

#include "QtRocket/file/svg/SvgExportOptions.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Error.h"
#include "goldens/GoldenData.h"
#include "goldens/SwingEntryPin.h"
#include "goldens/SwingPinJson.h"

namespace QtRocket::Gui::Test
{

namespace
{

using Json = nlohmann::json;
using QtRocket::Test::parseSwingEntryPin;
using QtRocket::Test::requireSwingPinArray;
using QtRocket::Test::requireSwingPinMembers;
using QtRocket::Test::SwingEntryPin;
using QtRocket::Test::swingPinBool;
using QtRocket::Test::swingPinCount;
using QtRocket::Test::SwingPinFormatError;
using QtRocket::Test::swingPinInt;
using QtRocket::Test::swingPinMember;
using QtRocket::Test::swingPinNumber;
using QtRocket::Test::swingPinString;
using QtRocket::Test::swingPinStrings;

[[nodiscard]] std::string stringOf(const Json& object, std::string_view key)
{
    return swingPinString(swingPinMember(object, key), key);
}

[[nodiscard]] bool boolOf(const Json& object, std::string_view key)
{
    return swingPinBool(swingPinMember(object, key), key);
}

[[nodiscard]] double numberOf(const Json& object, std::string_view key)
{
    return swingPinNumber(swingPinMember(object, key), key);
}

[[nodiscard]] int intOf(const Json& object, std::string_view key)
{
    return swingPinInt(swingPinMember(object, key), key);
}

[[nodiscard]] std::vector<std::string> stringsOf(const Json& object, std::string_view key)
{
    return swingPinStrings(swingPinMember(object, key), key);
}

/// A colour of the options, [red, green, blue]: java.awt.Color's components.
[[nodiscard]] Color colorOf(const Json& object, std::string_view key)
{
    const Json& value = swingPinMember(object, key);
    requireSwingPinArray(value, key, 3);
    const int red   = swingPinInt(value.at(0), key);
    const int green = swingPinInt(value.at(1), key);
    const int blue  = swingPinInt(value.at(2), key);
    for (const int component : {red, green, blue})
    {
        if (component < 0 || component > 255)
        {
            throw SwingPinFormatError(std::format("{}: a colour component {}", key, component));
        }
    }
    return {red, green, blue};
}

/// The eight options of "stored" and "options".
[[nodiscard]] SvgExportOptions optionsOf(const Json& value, std::string_view what)
{
    requireSwingPinMembers(value,
                           {"strokeColor", "strokeWidthMm", "drawCrosshair", "crosshairColor",
                            "crosshairSizeMm", "showLabels", "labelColor", "partSpacingM"},
                           what);
    return {colorOf(value, "strokeColor"),      numberOf(value, "strokeWidthMm"),
            boolOf(value, "drawCrosshair"),     colorOf(value, "crosshairColor"),
            numberOf(value, "crosshairSizeMm"), boolOf(value, "showLabels"),
            colorOf(value, "labelColor"),       numberOf(value, "partSpacingM")};
}

[[nodiscard]] SvgOptionsDialogFactsPin factsOf(const Json& value)
{
    requireSwingPinMembers(value,
                           {"title", "modality", "resizable", "defaultButton", "escape", "width",
                            "height", "dividerLocation", "resizeWeight"},
                           "dialog");
    SvgOptionsDialogFactsPin facts;
    facts.title               = stringOf(value, "title");
    facts.modality            = stringOf(value, "modality");
    facts.resizable           = boolOf(value, "resizable");
    const Json& defaultButton = swingPinMember(value, "defaultButton");
    if (!defaultButton.is_null())
    {
        facts.defaultButton = swingPinString(defaultButton, "defaultButton");
    }
    facts.escape          = boolOf(value, "escape");
    facts.width           = intOf(value, "width");
    facts.height          = intOf(value, "height");
    facts.dividerLocation = intOf(value, "dividerLocation");
    facts.resizeWeight    = numberOf(value, "resizeWeight");
    return facts;
}

[[nodiscard]] std::vector<SwingEntryPin> walkOf(const Json& value)
{
    requireSwingPinArray(value, "walk");
    std::vector<SwingEntryPin> walk;
    walk.reserve(value.size());
    for (std::size_t i = 0; i < value.size(); ++i)
    {
        walk.push_back(parseSwingEntryPin(value.at(i), i));
    }
    return walk;
}

[[nodiscard]] SvgOptionsTreePin treeOf(const Json& value)
{
    requireSwingPinMembers(value, {"rows", "opened", "selectAll", "selectNone"}, "tree");
    SvgOptionsTreePin tree;
    const Json&       rows = swingPinMember(value, "rows");
    requireSwingPinArray(rows, "rows");
    for (const Json& row : rows)
    {
        requireSwingPinMembers(row, {"path", "depth", "name", "class", "offered"}, "a row");
        tree.rows.push_back({.path      = stringOf(row, "path"),
                             .depth     = swingPinCount(swingPinMember(row, "depth"), "depth"),
                             .name      = stringOf(row, "name"),
                             .javaClass = stringOf(row, "class"),
                             .offered   = boolOf(row, "offered")});
    }
    tree.opened     = stringsOf(value, "opened");
    tree.selectAll  = stringsOf(value, "selectAll");
    tree.selectNone = stringsOf(value, "selectNone");
    return tree;
}

[[nodiscard]] SvgOptionsDialogCasePin caseOf(const Json& value)
{
    requireSwingPinMembers(
        value, {"name", "preferences", "selection", "stored", "dialog", "walk", "options", "tree"},
        "a case");
    return {.name        = stringOf(value, "name"),
            .preferences = stringOf(value, "preferences"),
            .selection   = stringsOf(value, "selection"),
            .stored      = optionsOf(swingPinMember(value, "stored"), "stored"),
            .dialog      = factsOf(swingPinMember(value, "dialog")),
            .walk        = walkOf(swingPinMember(value, "walk")),
            .options     = optionsOf(swingPinMember(value, "options"), "options"),
            .tree        = treeOf(swingPinMember(value, "tree"))};
}

/// The table @p root (SwingPinFormatError when it is none).
[[nodiscard]] SvgOptionsDialogPins pinsOf(const Json& root)
{
    requireSwingPinMembers(
        root,
        {"schema", "schemaVersion", "openrocket", "generator", "design", "noSelection", "cases"},
        "svg-options-dialog.json");
    if (stringOf(root, "schema") != "svg-options-dialog" ||
        intOf(root, "schemaVersion") != kSvgOptionsDialogPinsSchemaVersion)
    {
        throw SwingPinFormatError(std::format("not a table of schema svg-options-dialog version {}",
                                              kSvgOptionsDialogPinsSchemaVersion));
    }
    SvgOptionsDialogPins pins;
    pins.openrocketCommit = stringOf(swingPinMember(root, "openrocket"), "commit");
    const Json& design    = swingPinMember(root, "design");
    requireSwingPinMembers(design, {"file", "rocket", "components"}, "design");
    pins.designFile         = stringOf(design, "file");
    pins.rocketName         = stringOf(design, "rocket");
    pins.componentCount     = swingPinCount(swingPinMember(design, "components"), "components");
    const Json& noSelection = swingPinMember(root, "noSelection");
    requireSwingPinMembers(noSelection, {"title", "message"}, "noSelection");
    pins.noSelectionTitle   = stringOf(noSelection, "title");
    pins.noSelectionMessage = stringOf(noSelection, "message");
    const Json& cases       = swingPinMember(root, "cases");
    requireSwingPinArray(cases, "cases");
    for (const Json& entry : cases)
    {
        pins.cases.push_back(caseOf(entry));
    }
    return pins;
}

[[nodiscard]] Result<SvgOptionsDialogPins> loadPins()
{
    const Result<Json> root = QtRocket::Test::loadGoldenJson(
        std::filesystem::path("gui") / "svg-options-dialog" / "svg-options-dialog.json");
    if (!root.has_value())
    {
        return std::unexpected(root.error());
    }
    try
    {
        return pinsOf(*root);
    }
    catch (const SwingPinFormatError& error)
    {
        return fail(ErrorCode::PARSE, std::format("svg-options-dialog.json: {}", error.what()));
    }
}

}  // namespace

const Result<SvgOptionsDialogPins>& svgOptionsDialogPins()
{
    static const Result<SvgOptionsDialogPins> kPins = loadPins();
    return kPins;
}

const SvgOptionsDialogPins* svgOptionsDialogPinsOrFail()
{
    const Result<SvgOptionsDialogPins>& loaded = svgOptionsDialogPins();
    if (!loaded.has_value())
    {
        ADD_FAILURE() << loaded.error().toString();
        return nullptr;
    }
    return &*loaded;
}

}  // namespace QtRocket::Gui::Test

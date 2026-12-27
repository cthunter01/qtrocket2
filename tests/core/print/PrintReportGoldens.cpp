#include "print/PrintReportGoldens.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <expected>
#include <filesystem>
#include <format>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>

#include "QtRocket/figure/FigurePath.h"
#include "QtRocket/figure/PathSegment.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/print/PageSize.h"
#include "QtRocket/print/PaperOrientation.h"
#include "QtRocket/print/PaperSize.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/PrintStroke.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Geometry2D.h"
#include "TestPaths.h"
#include "file/DesignFileEnvironment.h"
#include "goldens/GoldenData.h"
#include "goldens/GoldenExamples.h"
#include "print/PrintTemplateDesigns.h"

namespace QtRocket::Test
{

namespace
{

constexpr std::string_view kFigureBox = "figure";
constexpr std::string_view kChartBox  = "chart";
constexpr std::string_view kIconBox   = "icon";

/// An empty array and an empty object, for a member that is missing.
[[nodiscard]] const nlohmann::json& emptyArray()
{
    static const nlohmann::json kEmpty = nlohmann::json::array();
    return kEmpty;
}

[[nodiscard]] const nlohmann::json& emptyObject()
{
    static const nlohmann::json kEmpty = nlohmann::json::object();
    return kEmpty;
}

/// The members of one JSON object of the family, each read with a check: a member that is missing
/// or of another type goes into the problems, and the answer is then a default.
class Fields
{
public:
    Fields(const nlohmann::json& object, std::string context, std::vector<std::string>& problems)
      : m_object(object.is_object() ? &object : &emptyObject()),
        m_context(std::move(context)),
        m_problems(&problems)
    {
        if (!object.is_object())
        {
            problem("is not an object");
        }
    }

    [[nodiscard]] const std::string& context() const noexcept { return m_context; }

    void problem(std::string_view what) const
    {
        m_problems->push_back(std::format("{}: {}", m_context, what));
    }

    [[nodiscard]] std::vector<std::string>& problems() const noexcept { return *m_problems; }

    /// True when the object has a member @p key that is not null.
    [[nodiscard]] bool has(std::string_view key) const
    {
        const auto it = m_object->find(key);
        return it != m_object->end() && !it->is_null();
    }

    [[nodiscard]] std::string text(std::string_view key) const
    {
        const auto it = m_object->find(key);
        if (it == m_object->end() || !it->is_string())
        {
            missing(key, "string");
            return {};
        }
        return it->get<std::string>();
    }

    /// A number, or one of the strings the family writes for the values JSON has no number for.
    [[nodiscard]] double number(std::string_view key) const
    {
        const auto                  it = m_object->find(key);
        const std::optional<double> value =
            it == m_object->end() ? std::nullopt : goldenNumber(*it);
        if (!value.has_value())
        {
            missing(key, "number");
            return 0.0;
        }
        return *value;
    }

    [[nodiscard]] int integer(std::string_view key) const
    {
        const auto it = m_object->find(key);
        if (it == m_object->end() || !it->is_number_integer())
        {
            missing(key, "integer");
            return 0;
        }
        return it->get<int>();
    }

    [[nodiscard]] bool flag(std::string_view key) const
    {
        const auto it = m_object->find(key);
        if (it == m_object->end() || !it->is_boolean())
        {
            missing(key, "boolean");
            return false;
        }
        return it->get<bool>();
    }

    [[nodiscard]] const nlohmann::json& array(std::string_view key) const
    {
        const auto it = m_object->find(key);
        if (it == m_object->end() || !it->is_array())
        {
            missing(key, "array");
            return emptyArray();
        }
        return *it;
    }

    [[nodiscard]] const nlohmann::json& object(std::string_view key) const
    {
        const auto it = m_object->find(key);
        if (it == m_object->end() || !it->is_object())
        {
            missing(key, "object");
            return emptyObject();
        }
        return *it;
    }

    /// The array @p key of @p count numbers (as many zeros when it is something else).
    [[nodiscard]] std::vector<double> numbers(std::string_view key, std::size_t count) const
    {
        std::vector<double>   values;
        const nlohmann::json& entries = array(key);
        for (const nlohmann::json& entry : entries)
        {
            const std::optional<double> value = goldenNumber(entry);
            if (value.has_value())
            {
                values.push_back(*value);
            }
        }
        if (values.size() != count || entries.size() != count)
        {
            missing(key, std::format("array of {} numbers", count));
            values.assign(count, 0.0);
        }
        return values;
    }

    /// The array @p key of integers.
    [[nodiscard]] std::vector<int> integers(std::string_view key) const
    {
        std::vector<int> values;
        for (const nlohmann::json& entry : array(key))
        {
            if (entry.is_number_integer())
            {
                values.push_back(entry.get<int>());
            }
            else
            {
                missing(key, "array of integers");
            }
        }
        return values;
    }

    /// The array @p key of strings.
    [[nodiscard]] std::vector<std::string> texts(std::string_view key) const
    {
        std::vector<std::string> values;
        for (const nlohmann::json& entry : array(key))
        {
            if (entry.is_string())
            {
                values.push_back(entry.get<std::string>());
            }
            else
            {
                missing(key, "array of strings");
            }
        }
        return values;
    }

private:
    void missing(std::string_view key, std::string_view type) const
    {
        problem(std::format(R"(no {} "{}")", type, key));
    }

    const nlohmann::json*     m_object;
    std::string               m_context;
    std::vector<std::string>* m_problems;
};

/// The failure of a file whose reading left @p problems (the first few of them).
[[nodiscard]] Error parseError(std::string_view file, const std::vector<std::string>& problems)
{
    constexpr std::size_t kMost   = 5;
    std::string           message = std::format("{}:", file);
    for (std::size_t i = 0; i < problems.size() && i < kMost; ++i)
    {
        message += std::format(" {};", problems[i]);
    }
    if (problems.size() > kMost)
    {
        message += std::format(" and {} more", problems.size() - kMost);
    }
    return Error{.code = ErrorCode::PARSE, .message = std::move(message), .where = {}};
}

[[nodiscard]] std::filesystem::path familyFile(std::string_view file)
{
    return std::filesystem::path{"print"} / "print-report" / std::string{file};
}

/// The members a case has in the manifest and in its own file alike: what is printed, of which
/// design, on which paper.
void readCaseKeys(const Fields& fields, PrintReportCase& reportCase)
{
    reportCase.kind   = fields.text("kind");
    reportCase.design = fields.text("design");

    const std::string paperName = fields.text("paper");
    if (const std::optional<PaperSize> paper = paperSizeFromName(paperName); paper.has_value())
    {
        reportCase.paper = *paper;
    }
    else
    {
        fields.problem(std::format("no paper \"{}\"", paperName));
    }
    const std::string orientationName = fields.text("orientation");
    if (const std::optional<PaperOrientation> orientation =
            paperOrientationFromName(orientationName);
        orientation.has_value())
    {
        reportCase.orientation = *orientation;
    }
    else
    {
        fields.problem(std::format("no orientation \"{}\"", orientationName));
    }
    reportCase.pageSize = orient(reportCase.orientation, paperPageSize(reportCase.paper));

    if (reportCase.kind == kPrintReportDesignReport)
    {
        reportCase.rotation = fields.number("rotation");
    }
    else if (reportCase.kind == kPrintReportPartsDetail)
    {
        reportCase.stages = fields.integers("stages");
    }
    else
    {
        fields.problem(std::format("no kind \"{}\"", reportCase.kind));
    }
    if (fields.has("presets"))
    {
        const std::string presets = fields.text("presets");
        reportCase.examplePresets = presets == "examples";
        if (!reportCase.examplePresets)
        {
            fields.problem(std::format("no presets \"{}\"", presets));
        }
    }
}

[[nodiscard]] PrintReportToolFix toolFixOf(const nlohmann::json&     entry,
                                           std::vector<std::string>& problems)
{
    const Fields fields(entry, "a tool fix", problems);
    return PrintReportToolFix{.switchName = fields.text("switch"),
                              .bug        = fields.text("bug"),
                              .kind       = fields.text("kind"),
                              .source     = fields.text("source"),
                              .java       = fields.text("java"),
                              .qtrocket   = fields.text("qtrocket"),
                              .rule       = fields.text("rule"),
                              .cases      = fields.texts("cases")};
}

[[nodiscard]] PrintReportCase manifestCaseOf(const nlohmann::json&     entry,
                                             std::vector<std::string>& problems)
{
    const Fields    named(entry, "a case", problems);
    PrintReportCase reportCase;
    reportCase.name = named.text("name");
    const Fields fields(entry, std::format("the case {}", reportCase.name), problems);
    readCaseKeys(fields, reportCase);
    reportCase.file  = fields.text("file");
    reportCase.pages = fields.integer("pages");
    return reportCase;
}

[[nodiscard]] Result<PrintReportManifest> readManifest()
{
    constexpr std::string_view   kFile = "manifest.json";
    const Result<nlohmann::json> json  = loadGoldenJson(familyFile(kFile));
    if (!json.has_value())
    {
        return std::unexpected(json.error());
    }
    std::vector<std::string> problems;
    const Fields             fields(*json, "the manifest", problems);
    PrintReportManifest      manifest;
    manifest.family = fields.text("family");
    manifest.itext  = fields.text("itext");
    const Fields openRocket(fields.object("openrocket"), "openrocket", problems);
    manifest.openRocketCommit = openRocket.text("commit");
    for (const nlohmann::json& entry : fields.array("toolFixes"))
    {
        manifest.toolFixes.push_back(toolFixOf(entry, problems));
    }
    for (const nlohmann::json& entry : fields.array("kept"))
    {
        const Fields kept(entry, "a kept rule", problems);
        manifest.kept.push_back({.caseName = kept.text("case"), .text = kept.text("kept")});
    }
    for (const nlohmann::json& entry : fields.array("designs"))
    {
        manifest.designs.push_back(Fields(entry, "a design", problems).text("source"));
    }
    for (const nlohmann::json& entry : fields.array("cases"))
    {
        manifest.cases.push_back(manifestCaseOf(entry, problems));
    }
    if (!problems.empty())
    {
        return std::unexpected(parseError(kFile, problems));
    }
    return manifest;
}

[[nodiscard]] PrintReportText textOf(const nlohmann::json& entry, std::string_view context,
                                     std::vector<std::string>& problems)
{
    const Fields              fields(entry, std::format("a text of {}", context), problems);
    const std::vector<double> rgb = fields.numbers("color", 3);
    return PrintReportText{
        .text   = fields.text("text"),
        .origin = {fields.number("x"), fields.number("y")},
        .width  = fields.number("width"),
        .size   = static_cast<float>(fields.number("size")),
        .bold   = fields.flag("bold"),
        .color =
            Color(static_cast<int>(rgb[0]), static_cast<int>(rgb[1]), static_cast<int>(rgb[2])),
    };
}

[[nodiscard]] PrintReportLine lineOf(const nlohmann::json& entry, std::string_view context,
                                     std::vector<std::string>& problems)
{
    const Fields fields(entry, std::format("a line of {}", context), problems);
    return PrintReportLine{.from  = {fields.number("x1"), fields.number("y1")},
                           .to    = {fields.number("x2"), fields.number("y2")},
                           .width = fields.number("width")};
}

[[nodiscard]] PrintReportBox boxOf(const nlohmann::json& entry, std::string_view context,
                                   std::vector<std::string>& problems)
{
    const Fields   fields(entry, std::format("a box of {}", context), problems);
    PrintReportBox box;
    box.kind   = fields.text("kind");
    box.bounds = {.x      = fields.number("x"),
                  .y      = fields.number("y"),
                  .width  = fields.number("width"),
                  .height = fields.number("height")};
    if (box.kind == kIconBox)
    {
        box.component   = fields.text("component");
        box.pixelWidth  = fields.integer("pixelWidth");
        box.pixelHeight = fields.integer("pixelHeight");
    }
    if (box.kind == kChartBox && fields.has("chart"))
    {
        box.chart = fields.integer("chart");
    }
    return box;
}

[[nodiscard]] std::vector<PrintReportPage> pagesOf(const nlohmann::json&     pages,
                                                   std::string_view          what,
                                                   std::vector<std::string>& problems)
{
    std::vector<PrintReportPage> result;
    for (const nlohmann::json& entry : pages)
    {
        const std::string context = std::format("{} {}", what, result.size() + 1);
        const Fields      fields(entry, context, problems);
        PrintReportPage   page;
        for (const nlohmann::json& text : fields.array("texts"))
        {
            page.texts.push_back(textOf(text, context, problems));
        }
        for (const nlohmann::json& line : fields.array("lines"))
        {
            page.lines.push_back(lineOf(line, context, problems));
        }
        for (const nlohmann::json& box : fields.array("boxes"))
        {
            page.boxes.push_back(boxOf(box, context, problems));
        }
        result.push_back(std::move(page));
    }
    return result;
}

[[nodiscard]] PrintReportFigure figureOf(const nlohmann::json&     entry,
                                         std::vector<std::string>& problems)
{
    const Fields              fields(entry, "the figure", problems);
    const std::vector<int>    translation = fields.integers("translation");
    const std::vector<int>    origin      = fields.integers("originPixels");
    const std::vector<double> bounds      = fields.numbers("subjectBounds", 4);
    const std::vector<double> transform   = fields.numbers("transform", 6);
    const std::vector<double> cg          = fields.numbers("cg", 2);
    const std::vector<double> cp          = fields.numbers("cp", 2);
    PrintReportFigure         figure;
    figure.pageImageableWidth  = fields.integer("pageImageableWidth");
    figure.pageImageableHeight = fields.integer("pageImageableHeight");
    figure.scale               = fields.number("scale");
    figure.heightLimited       = fields.flag("heightLimited");
    figure.figureWidth         = fields.number("figureWidth");
    figure.figureHeight        = fields.number("figureHeight");
    figure.figHeightPts        = fields.integer("figHeightPts");
    figure.diagramHeight       = fields.integer("diagramHeight");
    if (translation.size() == 2 && origin.size() == 2)
    {
        figure.translationX = translation[0];
        figure.translationY = translation[1];
        figure.originX      = origin[0];
        figure.originY      = origin[1];
    }
    else
    {
        fields.problem("the translation and the origin are not two integers each");
    }
    figure.subjectBounds = {
        .x = bounds[0], .y = bounds[1], .width = bounds[2], .height = bounds[3]};
    figure.graphicsOffsetY = fields.number("graphicsOffsetY");
    std::ranges::copy(transform, figure.transform.begin());
    figure.cg           = {cg[0], cg[1]};
    figure.cp           = {cp[0], cp[1]};
    figure.figureBottom = fields.number("figureBottom");
    figure.firstLine    = fields.integer("firstLine");
    if (fields.has("drawing"))
    {
        figure.drawing = fields.texts("drawing");
    }
    return figure;
}

[[nodiscard]] PrintReportFlight flightOf(const Fields& fields)
{
    return PrintReportFlight{.maxAltitude        = fields.number("maxAltitude"),
                             .flightTime         = fields.number("flightTime"),
                             .timeToApogee       = fields.number("timeToApogee"),
                             .optimumDelay       = fields.number("optimumDelay"),
                             .launchRodVelocity  = fields.number("launchRodVelocity"),
                             .maxVelocity        = fields.number("maxVelocity"),
                             .deploymentVelocity = fields.number("deploymentVelocity"),
                             .groundHitVelocity  = fields.number("groundHitVelocity")};
}

[[nodiscard]] PrintReportMotor motorOf(const Fields& fields)
{
    return PrintReportMotor{.stage          = fields.integer("stage"),
                            .stageMass      = fields.number("stageMass"),
                            .designation    = fields.text("designation"),
                            .count          = fields.integer("count"),
                            .averageThrust  = fields.number("averageThrust"),
                            .burnTime       = fields.number("burnTime"),
                            .maxThrust      = fields.number("maxThrust"),
                            .totalImpulse   = fields.number("totalImpulse"),
                            .thrustToWeight = fields.number("thrustToWeight"),
                            .propellantMass = fields.number("propellantMass"),
                            .diameter       = fields.number("diameter"),
                            .length         = fields.number("length")};
}

[[nodiscard]] PrintReportConfiguration configurationOf(const nlohmann::json&     entry,
                                                       std::vector<std::string>& problems)
{
    const Fields             named(entry, "a configuration", problems);
    PrintReportConfiguration configuration;
    configuration.id          = named.text("id");
    const std::string context = std::format("the configuration {}", configuration.id);
    const Fields      fields(entry, context, problems);
    if (fields.has("heading"))
    {
        configuration.heading = fields.text("heading");
    }
    if (fields.has("flight"))
    {
        configuration.flight =
            flightOf(Fields(fields.object("flight"), context + "'s flight", problems));
    }
    for (const nlohmann::json& motor : fields.array("motors"))
    {
        configuration.motors.push_back(motorOf(Fields(motor, context + "'s motor", problems)));
    }
    if (fields.has("total"))
    {
        const Fields total(fields.object("total"), context + "'s total", problems);
        configuration.total = PrintReportTotal{.stage          = total.integer("stage"),
                                               .motorCount     = total.integer("motorCount"),
                                               .totalImpulse   = total.number("totalImpulse"),
                                               .thrustToWeight = total.number("thrustToWeight"),
                                               .propellantMass = total.number("propellantMass")};
    }
    return configuration;
}

[[nodiscard]] PrintReportValues valuesOf(const nlohmann::json&     entry,
                                         std::vector<std::string>& problems)
{
    const Fields      fields(entry, "the values", problems);
    PrintReportValues values;
    values.stageCount              = fields.integer("stageCount");
    values.configurationStageCount = fields.integer("configurationStageCount");
    values.hasMotors               = fields.flag("hasMotors");
    values.mass                    = fields.number("mass");
    values.cg                      = fields.number("cg");
    values.cp                      = fields.number("cp");
    values.stability               = fields.number("stability");
    values.stabilityPrimary        = fields.number("stabilityPrimary");
    values.stabilitySecondary      = fields.number("stabilitySecondary");
    for (const nlohmann::json& configuration : fields.array("configurations"))
    {
        values.configurations.push_back(configurationOf(configuration, problems));
    }
    return values;
}

[[nodiscard]] Result<PrintReportCaseData> readCase(const PrintReportCase& reportCase)
{
    const Result<nlohmann::json> json = loadGoldenJson(familyFile(reportCase.file));
    if (!json.has_value())
    {
        return std::unexpected(json.error());
    }
    std::vector<std::string> problems;
    const Fields             fields(*json, "the case", problems);
    PrintReportCaseData      data;
    data.info.name = fields.text("case");
    readCaseKeys(fields, data.info);
    data.info.file = reportCase.file;

    // The file's own page size, which is the paper's in the orientation.
    const Fields size(fields.object("pageSize"), "pageSize", problems);
    data.info.pageSize = PageSize{.width    = static_cast<float>(size.number("width")),
                                  .height   = static_cast<float>(size.number("height")),
                                  .rotation = size.integer("rotation")};

    data.fixes = fields.texts("fixes");
    if (fields.has("fixesWithOthers"))
    {
        data.fixesWithOthers = fields.texts("fixesWithOthers");
    }
    data.pages      = pagesOf(fields.array("pages"), "page", problems);
    data.info.pages = static_cast<int>(data.pages.size());
    if (fields.has("javaPages"))
    {
        data.javaPages = pagesOf(fields.array("javaPages"), "Java's page", problems);
    }
    if (fields.has("figure"))
    {
        data.figure = figureOf(fields.object("figure"), problems);
    }
    if (fields.has("values"))
    {
        data.values = valuesOf(fields.object("values"), problems);
    }
    if (!problems.empty())
    {
        return std::unexpected(parseError(reportCase.file, problems));
    }
    return data;
}

// ---- The comparison of a page with the items of a page.

[[nodiscard]] bool within(double a, double b, double tolerance) noexcept
{
    return std::abs(a - b) <= tolerance;
}

[[nodiscard]] bool nearPoint(Point2D a, Point2D b) noexcept
{
    return within(a.x, b.x, kPrintReportPositionTolerance) &&
           within(a.y, b.y, kPrintReportPositionTolerance);
}

/// The same text in the same style, wherever it is.
[[nodiscard]] bool sameTextContent(const PrintReportText& a, const PrintReportText& b) noexcept
{
    return a.text == b.text && a.size == b.size && a.bold == b.bold && a.color == b.color;
}

[[nodiscard]] bool sameText(const PrintReportText& a, const PrintReportText& b) noexcept
{
    return sameTextContent(a, b) && nearPoint(a.origin, b.origin) &&
           within(a.width, b.width, kPrintReportWidthTolerance);
}

[[nodiscard]] bool sameLine(const PrintReportLine& a, const PrintReportLine& b) noexcept
{
    const bool sameWay  = nearPoint(a.from, b.from) && nearPoint(a.to, b.to);
    const bool otherWay = nearPoint(a.from, b.to) && nearPoint(a.to, b.from);
    return (sameWay || otherWay) && within(a.width, b.width, kPrintReportWidthTolerance);
}

/// A box of the same kind (and an icon of the same component), wherever it is.
[[nodiscard]] bool sameBoxContent(const PrintReportBox& a, const PrintReportBox& b) noexcept
{
    return a.kind == b.kind && a.component == b.component;
}

[[nodiscard]] bool sameBox(const PrintReportBox& a, const PrintReportBox& b) noexcept
{
    return sameBoxContent(a, b) && within(a.bounds.x, b.bounds.x, kPrintReportPositionTolerance) &&
           within(a.bounds.y, b.bounds.y, kPrintReportPositionTolerance) &&
           within(a.bounds.x + a.bounds.width, b.bounds.x + b.bounds.width,
                  kPrintReportPositionTolerance) &&
           within(a.bounds.y + a.bounds.height, b.bounds.y + b.bounds.height,
                  kPrintReportPositionTolerance);
}

[[nodiscard]] std::string placeOf(const PrintReportText& text)
{
    return std::format("({:.3f}, {:.3f}) width {:.3f}", text.origin.x, text.origin.y, text.width);
}

[[nodiscard]] std::string describe(const PrintReportText& text)
{
    return std::format("text \"{}\" {} pt{} color {},{},{} at {}", text.text, text.size,
                       text.bold ? " bold" : "", text.color.red(), text.color.green(),
                       text.color.blue(), placeOf(text));
}

[[nodiscard]] std::string describe(const PrintReportLine& line)
{
    return std::format("line ({:.3f}, {:.3f}) to ({:.3f}, {:.3f}) width {:.3f}", line.from.x,
                       line.from.y, line.to.x, line.to.y, line.width);
}

[[nodiscard]] std::string placeOf(const PrintReportBox& box)
{
    return std::format("({:.3f}, {:.3f}) size {:.3f} x {:.3f}", box.bounds.x, box.bounds.y,
                       box.bounds.width, box.bounds.height);
}

[[nodiscard]] std::string describe(const PrintReportBox& box)
{
    return std::format("{}{}{} at {}", box.kind, box.component.empty() ? "" : " ", box.component,
                       placeOf(box));
}

/// The items of a page as the family would describe them, and those it has no words for.
struct ReadBack
{
    std::vector<PrintReportText> texts;
    std::vector<PrintReportLine> lines;
    std::vector<PrintReportBox>  boxes;
    std::vector<std::string>     others;
};

/// A black STROKE of straight segments as its lines (a border's one, a box's four), or nothing.
[[nodiscard]] std::vector<PrintReportLine> linesOf(const PrintItem& item)
{
    const std::vector<PathSegment>& segments = item.path().segments();
    std::vector<PrintReportLine>    lines;
    if (item.kind() != PrintItem::Kind::STROKE || item.color() != Color::black() ||
        segments.size() < 2 || segments.front().type != PathSegment::Type::MOVE_TO)
    {
        return lines;
    }
    const auto    width = static_cast<double>(item.stroke().getLineWidth());
    const Point2D start = segments.front().points.front();
    Point2D       from  = start;
    for (std::size_t i = 1; i < segments.size(); ++i)
    {
        const bool closes =
            segments[i].type == PathSegment::Type::CLOSE && i + 1 == segments.size();
        if (segments[i].type != PathSegment::Type::LINE_TO && !closes)
        {
            return {};
        }
        const Point2D to = closes ? start : segments[i].points.front();
        lines.push_back({.from = from, .to = to, .width = width});
        from = to;
    }
    return lines;
}

[[nodiscard]] PrintReportBox boxOfItem(const PrintItem& item)
{
    PrintReportBox box;
    box.bounds = item.bounds();
    switch (item.kind())
    {
        case PrintItem::Kind::FIGURE:
            box.kind = kFigureBox;
            break;
        case PrintItem::Kind::CHART:
            box.kind = kChartBox;
            break;
        default:
            box.kind      = kIconBox;
            box.component = className(item.iconKind());
            break;
    }
    return box;
}

[[nodiscard]] ReadBack readBack(std::span<const PrintItem> items)
{
    ReadBack page;
    for (const PrintItem& item : items)
    {
        if (item.kind() == PrintItem::Kind::TEXT && item.font() == PrintItem::Font::REPORT_SERIF &&
            item.rotation() == 0.0)
        {
            page.texts.push_back({.text   = std::string(item.textString()),
                                  .origin = item.origin(),
                                  .width  = static_cast<double>(item.width()),
                                  .size   = item.pointSize(),
                                  .bold   = item.bold(),
                                  .color  = item.color()});
        }
        else if (const std::vector<PrintReportLine> lines = linesOf(item); !lines.empty())
        {
            page.lines.insert(page.lines.end(), lines.begin(), lines.end());
        }
        else if (item.isBox())
        {
            page.boxes.push_back(boxOfItem(item));
        }
        else
        {
            std::ostringstream text;
            text << item;
            page.others.push_back(text.str());
        }
    }
    return page;
}

/// Gives each of @p expected the first of @p actual that is the same and that no other took;
/// the indices of those of @p expected that found none.
template <class Entry, class Same>
[[nodiscard]] std::vector<std::size_t> takeTheSame(const std::vector<Entry>& expected,
                                                   const std::vector<Entry>& actual,
                                                   std::vector<bool>& taken, Same same)
{
    std::vector<std::size_t> unmatched;
    for (std::size_t wanted = 0; wanted < expected.size(); ++wanted)
    {
        bool found = false;
        for (std::size_t i = 0; i < actual.size() && !found; ++i)
        {
            if (!taken[i] && same(actual[i], expected[wanted]))
            {
                taken[i] = true;
                found    = true;
            }
        }
        if (!found)
        {
            unmatched.push_back(wanted);
        }
    }
    return unmatched;
}

/// The nearest of @p actual that no expected entry took and that has the content of @p wanted.
template <class Entry, class SameContent, class Distance>
[[nodiscard]] std::optional<std::size_t> nearestOfTheContent(const Entry&              wanted,
                                                             const std::vector<Entry>& actual,
                                                             const std::vector<bool>&  taken,
                                                             SameContent               sameContent,
                                                             Distance                  distanceOf)
{
    std::optional<std::size_t> nearest;
    for (std::size_t i = 0; i < actual.size(); ++i)
    {
        if (taken[i] || !sameContent(actual[i], wanted))
        {
            continue;
        }
        if (!nearest.has_value() ||
            distanceOf(actual[i], wanted) < distanceOf(actual[*nearest], wanted))
        {
            nearest = i;
        }
    }
    return nearest;
}

template <class Entry>
void addLeftOvers(const std::vector<Entry>& actual, const std::vector<bool>& taken,
                  std::vector<std::string>& differences)
{
    for (std::size_t i = 0; i < actual.size(); ++i)
    {
        if (!taken[i])
        {
            differences.push_back(std::format("left-over item: {}", describe(actual[i])));
        }
    }
}

void addTextDifferences(const std::vector<PrintReportText>& expected,
                        const std::vector<PrintReportText>& actual,
                        std::vector<std::string>&           differences)
{
    std::vector<bool> taken(actual.size(), false);
    for (const std::size_t index : takeTheSame(expected, actual, taken, sameText))
    {
        const PrintReportText&           wanted = expected[index];
        const std::optional<std::size_t> other =
            nearestOfTheContent(wanted, actual, taken, sameTextContent,
                                [](const PrintReportText& a, const PrintReportText& b) {
                                    return distance(a.origin, b.origin);
                                });
        if (!other.has_value())
        {
            differences.push_back(std::format("missing text: {}", describe(wanted)));
            continue;
        }
        taken[*other] = true;
        differences.push_back(std::format(
            "{}: {}, found at {}",
            nearPoint(actual[*other].origin, wanted.origin) ? "wrong width" : "moved text",
            describe(wanted), placeOf(actual[*other])));
    }
    addLeftOvers(actual, taken, differences);
}

void addLineDifferences(const std::vector<PrintReportLine>& expected,
                        const std::vector<PrintReportLine>& actual,
                        std::vector<std::string>&           differences)
{
    std::vector<bool> taken(actual.size(), false);
    for (const std::size_t index : takeTheSame(expected, actual, taken, sameLine))
    {
        differences.push_back(std::format("missing line: {}", describe(expected[index])));
    }
    addLeftOvers(actual, taken, differences);
}

void addBoxDifferences(const std::vector<PrintReportBox>& expected,
                       const std::vector<PrintReportBox>& actual,
                       std::vector<std::string>&          differences)
{
    std::vector<bool> taken(actual.size(), false);
    for (const std::size_t index : takeTheSame(expected, actual, taken, sameBox))
    {
        const PrintReportBox&            wanted = expected[index];
        const std::optional<std::size_t> other  = nearestOfTheContent(
            wanted, actual, taken, sameBoxContent,
            [](const PrintReportBox& a, const PrintReportBox& b) {
                return distance(Point2D{a.bounds.x, a.bounds.y}, Point2D{b.bounds.x, b.bounds.y});
            });
        if (!other.has_value())
        {
            differences.push_back(std::format("missing box: {}", describe(wanted)));
            continue;
        }
        taken[*other] = true;
        differences.push_back(
            std::format("wrong box: {}, found at {}", describe(wanted), placeOf(actual[*other])));
    }
    addLeftOvers(actual, taken, differences);
}

/// The component kind of the Java class @p name ("NoseCone").
[[nodiscard]] std::optional<ComponentKind> componentKindOfClass(std::string_view name)
{
    for (const ComponentKind kind : kAllComponentKinds)
    {
        if (className(kind) == name)
        {
            return kind;
        }
    }
    return std::nullopt;
}

[[nodiscard]] std::optional<PrintItem> itemOf(const PrintReportBox& box)
{
    if (box.kind == kFigureBox)
    {
        return PrintItem::box(PrintItem::Kind::FIGURE, box.bounds, 0);
    }
    if (box.kind == kChartBox)
    {
        return PrintItem::box(PrintItem::Kind::CHART, box.bounds, 0);
    }
    const std::optional<ComponentKind> component =
        box.kind == kIconBox ? componentKindOfClass(box.component) : std::nullopt;
    if (!component.has_value())
    {
        return std::nullopt;
    }
    return PrintItem::icon(box.bounds, *component);
}

}  // namespace

std::filesystem::path printReportGoldenDir()
{
    return goldensDir() / "print" / "print-report";
}

const Result<PrintReportManifest>& printReportManifest()
{
    static const Result<PrintReportManifest> kManifest = readManifest();
    return kManifest;
}

std::vector<PrintReportCase> printReportCases(std::string_view kind)
{
    std::vector<PrintReportCase>       cases;
    const Result<PrintReportManifest>& manifest = printReportManifest();
    if (!manifest.has_value())
    {
        return cases;
    }
    for (const PrintReportCase& reportCase : manifest->cases)
    {
        if (reportCase.kind == kind)
        {
            cases.push_back(reportCase);
        }
    }
    return cases;
}

std::string printReportCaseTestName(const ::testing::TestParamInfo<PrintReportCase>& info)
{
    std::string name = info.param.name;
    std::ranges::replace(name, '-', '_');
    return name;
}

const Result<PrintReportCaseData>& loadPrintReportCase(const PrintReportCase& reportCase)
{
    // The files by name; a map's nodes stay where they are. The tests of one process ask from one
    // thread.
    static std::map<std::string, Result<PrintReportCaseData>, std::less<>> s_files;
    const auto found = s_files.find(reportCase.file);
    if (found != s_files.end())
    {
        return found->second;
    }
    return s_files.emplace(reportCase.file, readCase(reportCase)).first->second;
}

std::filesystem::path printReportDesignPath(const PrintReportCase& reportCase)
{
    // The designs are "data/..." (the shipped examples) or "tests/data/..." (the family's own).
    constexpr std::string_view kShipped = "data/";
    constexpr std::string_view kTests   = "tests/data/";
    const std::string_view     design   = reportCase.design;
    if (design.starts_with(kTests))
    {
        return testDataDir() / std::filesystem::path{std::string{design.substr(kTests.size())}};
    }
    if (design.starts_with(kShipped))
    {
        return dataDir() / std::filesystem::path{std::string{design.substr(kShipped.size())}};
    }
    return std::filesystem::path{reportCase.design};
}

Result<LoadedDocument> loadPrintReportDesign(const PrintReportCase& reportCase)
{
    const std::filesystem::path path = printReportDesignPath(reportCase);
    if (!reportCase.examplePresets)
    {
        return loadSettledPrintDesign(path);
    }
    const GoldenExample design{
        .name = reportCase.name, .file = reportCase.name, .original = path, .resave = path};
    return loadSettledGoldenExample(design, ExampleSource::ORIGINAL,
                                    DesignFileEnvironment::Presets::EXAMPLES);
}

std::vector<PrintReportPage> printReportPagesOf(const nlohmann::json& pages, std::string_view what,
                                                std::vector<std::string>& problems)
{
    return pagesOf(pages, what, problems);
}

std::vector<PrintItem> printReportItemsOf(const PrintReportPage& page)
{
    std::vector<PrintItem> items;
    items.reserve(page.texts.size() + page.lines.size() + page.boxes.size());
    for (const PrintReportText& text : page.texts)
    {
        items.push_back(PrintItem::reportText(text.text, text.origin, text.size, text.bold,
                                              text.color, static_cast<float>(text.width)));
    }
    for (const PrintReportLine& line : page.lines)
    {
        FigurePath path;
        path.moveTo(line.from.x, line.from.y);
        path.lineTo(line.to.x, line.to.y);
        items.push_back(PrintItem::stroke(
            std::move(path), PrintStroke(static_cast<float>(line.width)), Color::black()));
    }
    for (const PrintReportBox& box : page.boxes)
    {
        if (std::optional<PrintItem> item = itemOf(box); item.has_value())
        {
            items.push_back(std::move(*item));
        }
    }
    return items;
}

std::vector<std::string> printReportPageDifferences(const PrintReportPage&     expected,
                                                    std::span<const PrintItem> items)
{
    const ReadBack           actual = readBack(items);
    std::vector<std::string> differences;
    addTextDifferences(expected.texts, actual.texts, differences);
    addLineDifferences(expected.lines, actual.lines, differences);
    addBoxDifferences(expected.boxes, actual.boxes, differences);
    for (const std::string& other : actual.others)
    {
        differences.push_back(std::format("left-over item: {}", other));
    }
    return differences;
}

}  // namespace QtRocket::Test

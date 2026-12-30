#include "QtRocket/print/DesignReport.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/mass/MassCalculator.h"
#include "QtRocket/motor/Motor.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/print/DesignReportFigure.h"
#include "QtRocket/print/DesignReportPhysics.h"
#include "QtRocket/print/DesignReportSimulations.h"
#include "QtRocket/print/DesignReportTexts.h"
#include "QtRocket/print/PageSize.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/ReportFlow.h"
#include "QtRocket/print/ReportParagraph.h"
#include "QtRocket/print/ReportTable.h"
#include "QtRocket/print/ReportTextMeasurer.h"
#include "QtRocket/print/ReportTextStyle.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/FlightConfigurationId.h"
#include "QtRocket/rocket/MotorConfiguration.h"
#include "QtRocket/rocket/MotorMount.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/simulation/FlightData.h"
#include "QtRocket/simulation/FlightDataBranch.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/Chars.h"
#include "QtRocket/util/DecimalFormat.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Geometry2D.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket
{

namespace
{

/// DesignReport.GRAVITY_CONSTANT.
constexpr double kGravityConstant = 9.80665;

/// How many lines of text stand below the figure.
constexpr int kDataLineCount = 6;

/// The leading of a configuration's heading: none for the first, which stands where the flow
/// is, and 25 for every other one.
constexpr float kFirstHeadingLeading = 0.0F;
constexpr float kHeadingLeading      = 25.0F;
constexpr float kHeadingSpacingAfter = 3.0F;

/// The left padding of the motor table's first column (addMotorData()'s mPad).
constexpr float kMotorPadding = 10.0F;

/// The columns of the motor table.
constexpr int kMotorColumns = 8;

/// @p text without the control characters below U+0020, which the reports' font has no glyph
/// for: iText leaves them out of a text it shows, as the flow's paragraphs do.
[[nodiscard]] std::string printable(std::string_view text)
{
    std::string kept;
    kept.reserve(text.size());
    for (const char c : text)
    {
        if (static_cast<unsigned char>(c) >= 0x20U)
        {
            kept.push_back(c);
        }
    }
    return kept;
}

/// The six lines below the figure: canvas.showText() and newlineShowText() of
/// DesignReport.writeToDocument(), each text an item of its own that starts where the one before
/// it on the line ends.
class DataLines
{
public:
    DataLines(ReportFlow& flow, const ReportTextMeasurer& measurer,
              const DesignReportFigure& figure) noexcept
      : m_flow(&flow), m_measurer(&measurer), m_figure(&figure)
    {
    }

    /// Starts line @p index.
    void startLine(int index) noexcept
    {
        m_x        = DesignReport::kDataLineX;
        m_baseline = m_figure->lineBaseline(index);
    }

    /// Shows @p text at the end of the line.
    void show(std::string_view text)
    {
        std::string shown = printable(text);
        if (shown.empty())
        {
            return;
        }
        const ReportTextStyle style = ReportTextStyle::normalStyle();
        const float           width = m_measurer->textWidth(shown, style);
        m_flow->addItem(PrintItem::reportText(
            std::move(shown), Point2D{static_cast<double>(m_x), static_cast<double>(m_baseline)},
            style.size, style.bold, style.color, width));
        m_x += width;
    }

private:
    ReportFlow*               m_flow;
    const ReportTextMeasurer* m_measurer;
    const DesignReportFigure* m_figure;
    float                     m_x{DesignReport::kDataLineX};
    float                     m_baseline{0.0F};
};

/// ITextHelper.createCell(text, 2, 2): a cell of the flight table.
[[nodiscard]] ReportCell flightCell(std::string text)
{
    return ReportCell::ofText(std::move(text), ReportTextStyle::normalStyle());
}

/// The values of @p flight that the flight table prints.
[[nodiscard]] DesignReport::FlightValues flightValuesOf(const FlightData& flight)
{
    // FlightDataBranch branch = new FlightDataBranch(); the first branch when there is one.
    const double optimumDelay = flight.getBranchCount() > 0 ? flight.getBranch(0).getOptimumDelay()
                                                            : FlightDataBranch().getOptimumDelay();
    return {.maxAltitude        = flight.getMaxAltitude(),
            .flightTime         = flight.getFlightTime(),
            .timeToApogee       = flight.getTimeToApogee(),
            .optimumDelay       = optimumDelay,
            .launchRodVelocity  = flight.getLaunchRodVelocity(),
            .maxVelocity        = flight.getMaxVelocity(),
            .deploymentVelocity = flight.getDeploymentVelocity(),
            .groundHitVelocity  = flight.getGroundHitVelocity()};
}

/// The parent table's left cell (addFlightData()): the flight table of @p values, or without
/// flight data an empty cell, each with the border on its right, drawn inside its edge (the
/// cell's setBorderWidthTop(0) makes its borders variable).
[[nodiscard]] ReportCell flightDataCell(const std::optional<DesignReport::FlightValues>& values,
                                        const DesignReportTexts&                         texts)
{
    // An empty cell is a PdfPCell without content: its paddings alone, so the row is as high as
    // the motor table.
    ReportCell cell;
    if (values.has_value())
    {
        const Unit& distanceUnit   = unitGroup(UnitGroupId::DISTANCE).getDefaultUnit();
        const Unit& velocityUnit   = unitGroup(UnitGroupId::VELOCITY).getDefaultUnit();
        const Unit& flightTimeUnit = unitGroup(UnitGroupId::LONG_TIME).getDefaultUnit();

        ReportTable labels({3.0F, 2.0F});
        labels.addCell(flightCell(texts.altitude));
        labels.addCell(flightCell(distanceUnit.toStringUnit(values->maxAltitude)));
        labels.addCell(flightCell(texts.flightTime));
        labels.addCell(flightCell(flightTimeUnit.toStringUnit(values->flightTime)));
        labels.addCell(flightCell(texts.timeToApogee));
        labels.addCell(flightCell(flightTimeUnit.toStringUnit(values->timeToApogee)));
        labels.addCell(flightCell(texts.optimumDelay));
        labels.addCell(flightCell(flightTimeUnit.toStringUnit(values->optimumDelay)));
        labels.addCell(flightCell(texts.velocityOffPad));
        labels.addCell(flightCell(velocityUnit.toStringUnit(values->launchRodVelocity)));
        labels.addCell(flightCell(texts.maxVelocity));
        labels.addCell(flightCell(velocityUnit.toStringUnit(values->maxVelocity)));
        labels.addCell(flightCell(texts.deploymentVelocity));
        labels.addCell(flightCell(velocityUnit.toStringUnit(values->deploymentVelocity)));
        labels.addCell(flightCell(texts.landingVelocity));
        labels.addCell(flightCell(velocityUnit.toStringUnit(values->groundHitVelocity)));
        // Add the table to the parent; have to wrap it in a cell
        cell = ReportCell::ofTable(std::move(labels));
    }
    cell.borderRight  = true;
    cell.insetBorders = true;
    return cell;
}

/// A cell of the motor table: @p text in @p style, with a border above or below it; the first
/// column's cells are padded on the left.
[[nodiscard]] ReportCell motorCell(std::string text, const ReportTextStyle& style, bool top,
                                   bool bottom, bool firstColumn)
{
    ReportCell cell   = ReportCell::ofText(std::move(text), style);
    cell.borderTop    = top;
    cell.borderBottom = bottom;
    if (firstColumn)
    {
        cell.paddingLeft = kMotorPadding;
    }
    return cell;
}

/// Adds a row of the motor table: its eight texts in the normal style, each with a border above
/// it when @p topBorder.
void addMotorRow(ReportTable& table, std::array<std::string, kMotorColumns> row, bool topBorder)
{
    bool first = true;
    for (std::string& text : row)
    {
        table.addCell(
            motorCell(std::move(text), ReportTextStyle::normalStyle(), topBorder, false, first));
        first = false;
    }
}

/// The motor table of a configuration, and what its rows hold.
struct MotorTable
{
    ReportTable                             table{ReportTable::ofColumns(kMotorColumns)};
    std::vector<DesignReport::MotorRow>     rows;
    std::optional<DesignReport::MotorTotal> total;
};

/// The row of @p motor, @p count times in its mount, below the stage @p stage of the mass
/// @p stageMass.
[[nodiscard]] DesignReport::MotorRow motorRowOf(const Motor& motor, int count, int stage,
                                                double stageMass)
{
    return {.stage          = stage,
            .stageMass      = stageMass,
            .designation    = motor.getDesignation(),
            .count          = count,
            .averageThrust  = motor.getAverageThrustEstimate(),
            .burnTime       = motor.getBurnTimeEstimate(),
            .maxThrust      = motor.getMaxThrustEstimate(),
            .totalImpulse   = motor.getTotalImpulseEstimate(),
            .thrustToWeight = motor.getAverageThrustEstimate() / (stageMass * kGravityConstant),
            .propellantMass = motor.getLaunchMass() - motor.getBurnoutMass(),
            .diameter       = motor.getDiameter(),
            .length         = motor.getLength()};
}

/// The eight texts of @p row.
[[nodiscard]] std::array<std::string, kMotorColumns> motorTextsOf(const DesignReport::MotorRow& row)
{
    const Unit& forceUnit   = unitGroup(UnitGroupId::FORCE).getDefaultUnit();
    const Unit& timeUnit    = unitGroup(UnitGroupId::LONG_TIME).getDefaultUnit();
    const Unit& impulseUnit = unitGroup(UnitGroupId::IMPULSE).getDefaultUnit();
    const Unit& massUnit    = unitGroup(UnitGroupId::MASS).getDefaultUnit();
    const Unit& motorUnit   = unitGroup(UnitGroupId::MOTOR_DIMENSIONS).getDefaultUnit();

    std::string name = row.designation;
    if (row.count > 1)
    {
        name += std::format(" ({}{})", Chars::kTimes, row.count);
    }
    return {std::move(name),
            forceUnit.toStringUnit(row.averageThrust),
            timeUnit.toStringUnit(row.burnTime),
            forceUnit.toStringUnit(row.maxThrust),
            impulseUnit.toStringUnit(row.totalImpulse),
            DecimalFormat("0.00").format(row.thrustToWeight) + ":1",
            massUnit.toStringUnit(row.propellantMass),
            std::format("{}/{} {}", motorUnit.toString(row.diameter),
                        motorUnit.toString(row.length), motorUnit.getUnit())};
}

/// The motor table of the configuration @p fcid of @p rocket (addMotorData()): the headings, a
/// row for every motor mount that has a motor, in the order of the rocket's tree, and the sums'
/// row when there is more than one motor.
///
/// The stages are activated on a clone of the configuration (OpenRocket activates them in the
/// design: DesignReport.h).
[[nodiscard]] MotorTable motorTableOf(const Rocket& rocket, const FlightConfigurationId& fcid,
                                      const DesignReportTexts& texts)
{
    MotorTable result;
    bool       firstHeading = true;
    for (const std::string* heading :
         {&texts.motor, &texts.averageThrust, &texts.burnTime, &texts.maxThrust,
          &texts.totalImpulse, &texts.thrustToWeight, &texts.motorWeight, &texts.size})
    {
        result.table.addCell(
            motorCell(*heading, ReportTextStyle::smallStyle(), false, true, firstHeading));
        firstHeading = false;
    }

    FlightConfiguration config = rocket.getFlightConfiguration(fcid).clone();

    DesignReport::MotorTotal total;
    double                   stageMass = 0;
    bool                     topBorder = false;
    for (const RocketComponent& component : rocket.subtree())
    {
        if (const auto* stage = dynamic_cast<const AxialStage*>(&component))
        {
            config.activateStagesThrough(*stage);
            stageMass   = MassCalculator::calculateLaunch(config).getMass();
            total.stage = stage->getStageNumber();
            // Calculate total thrust-to-weight from only lowest stage motors
            total.thrustToWeight = 0;
            topBorder            = true;
        }

        const auto* mount = dynamic_cast<const MotorMount*>(&component);
        if (mount == nullptr || !mount->isMotorMount())
        {
            continue;
        }
        const std::shared_ptr<const Motor>& motor = mount->getMotorConfig(fcid).getMotor();
        if (motor == nullptr)
        {
            continue;
        }
        DesignReport::MotorRow row = motorRowOf(
            *motor, mount->getMotorCountIncludingAssemblyCopies(), total.stage, stageMass);
        addMotorRow(result.table, motorTextsOf(row), topBorder);
        topBorder = false;

        // Sum up total count
        total.motorCount += row.count;
        total.propellantMass += row.propellantMass * row.count;
        total.totalImpulse += row.totalImpulse * row.count;
        total.thrustToWeight += row.thrustToWeight * row.count;
        result.rows.push_back(std::move(row));
    }

    if (total.motorCount > 1)
    {
        const Unit& impulseUnit = unitGroup(UnitGroupId::IMPULSE).getDefaultUnit();
        const Unit& massUnit    = unitGroup(UnitGroupId::MASS).getDefaultUnit();
        addMotorRow(result.table,
                    {texts.total, std::string{}, std::string{}, std::string{},
                     impulseUnit.toStringUnit(total.totalImpulse),
                     DecimalFormat("0.00").format(total.thrustToWeight) + ":1",
                     massUnit.toStringUnit(total.propellantMass), std::string{}},
                    true);
        result.total = total;
    }
    return result;
}

/// The name of the configuration @p fcid of @p rocket as the report's heading has it
/// (descriptor.format(rocket, fcid)): the motors of its active stages; for the selected
/// configuration those of every stage, as OpenRocket's report makes every stage of it active
/// before it prints anything.
[[nodiscard]] std::string configurationNameOf(const Rocket&                rocket,
                                              const FlightConfigurationId& fcid,
                                              const Preferences&           preferences)
{
    const FlightConfiguration& configuration = rocket.getFlightConfiguration(fcid);
    const FlightConfiguration& selected      = rocket.getSelectedConfiguration();
    if (&configuration != &selected || selected.getActiveStageCount() == selected.getStageCount())
    {
        return configuration.getName(preferences);
    }
    // A name is made of the stages that are active in its rocket's configuration of the id, so a
    // clone of the configuration would not do: a copy of the rocket, which the design never sees.
    const std::unique_ptr<Rocket> copy       = rocket.copyRocketWithOriginalId();
    FlightConfiguration&          everyStage = copy->getSelectedConfiguration();
    everyStage.setAllStages();
    return everyStage.getName(preferences);
}

/// True when the first character of @p name is a '[' that its last one closes.
[[nodiscard]] bool isInOnePairOfBrackets(std::string_view name) noexcept
{
    if (!name.starts_with('['))
    {
        return false;
    }
    int depth = 0;
    for (std::size_t i = 0; i < name.size(); ++i)
    {
        if (name[i] == '[')
        {
            ++depth;
        }
        else if (name[i] == ']' && --depth == 0)
        {
            return i + 1 == name.size();
        }
    }
    return false;
}

/// True for a length a page can have.
[[nodiscard]] bool isPageLength(float length) noexcept
{
    return std::isfinite(length) && length > 2.0F * ReportFlow::kMargin;
}

}  // namespace

std::string DesignReport::strippedOfBrackets(std::string_view name)
{
    if (isInOnePairOfBrackets(name))
    {
        name.remove_prefix(1);
        name.remove_suffix(1);
    }
    return std::string{name};
}

Result<DesignReport> DesignReport::create(const OpenRocketDocument& document,
                                          const PageSize& pageSize, double rotation,
                                          const Preferences&        preferences,
                                          const ReportTextMeasurer& measurer,
                                          const DesignReportTexts& texts, bool simulationsUpdated)
{
    if (!isPageLength(pageSize.width) || !isPageLength(pageSize.height))
    {
        return fail(ErrorCode::INVALID_ARGUMENT,
                    std::format("The design report cannot be laid out on a page of {} by {} "
                                "points.",
                                pageSize.width, pageSize.height));
    }
    if (!std::isfinite(rotation))
    {
        return fail(ErrorCode::INVALID_ARGUMENT,
                    "The design report's figure cannot be turned by an angle that is not finite.");
    }

    const Rocket& rocket = document.getRocket();
    DesignReport  report;
    report.m_pageSize = pageSize;

    ReportFlow flow(pageSize, measurer);
    // PrintUtilities.addText(document, PrintUtilities.BIG_BOLD, ROCKET_DESIGN).
    flow.add(ReportParagraph::ofText(texts.rocketDesign, ReportTextStyle::bigBoldStyle(),
                                     ReportParagraph::kDefaultLeading));

    // Every stage, on a clone: OpenRocket's configuration.setAllStages() changes the design
    // (DesignReport.h), and its numbers are those of the stages that were active before
    // (DesignReportPhysics.h).
    FlightConfiguration configuration = rocket.getSelectedConfiguration().clone();
    configuration.setAllStages();
    report.m_physics = DesignReportPhysics::compute(rocket, configuration, preferences);
    report.m_figure =
        DesignReportFigure::create(pageSize, configuration, rotation, report.m_physics);
    report.m_stageCount = static_cast<int>(rocket.getStageCount());
    report.m_hasMotors  = configuration.hasMotors();

    const DesignReportFigure& figure = report.m_figure;
    if (figure.drawn())
    {
        flow.addItem(PrintItem::box(PrintItem::Kind::FIGURE, figure.bounds(), kFigureReference));
    }

    DataLines lines(flow, measurer, figure);
    int       line = 0;
    lines.startLine(line++);
    lines.show(rocket.getName());

    lines.startLine(line++);
    lines.show(texts.stages);
    lines.show(std::format("{}", rocket.getStageCount()));

    lines.startLine(line++);
    if (!configuration.hasMotors())
    {
        lines.show(texts.massEmpty);
    }
    else if (configuration.getStageCount() > 1)
    {
        lines.show(texts.massWithMotors);
    }
    else
    {
        lines.show(texts.massWithMotor);
    }
    lines.show(report.m_physics.massText);

    lines.startLine(line++);
    lines.show(texts.stability);
    lines.show(report.m_physics.stabilityText);

    lines.startLine(line++);
    lines.show(texts.cg);
    lines.show(report.m_physics.cgText);

    lines.startLine(line++);
    lines.show(texts.cp);
    lines.show(report.m_physics.cpText);

    // Move the internal pointer of the document below the rocket diagram and the key attributes:
    // (int) (pageSize.getHeight() - (finalY - initialY + diagramHeight)), the text's height the
    // five line feeds after the first line, in iText's floats.
    const float textHeight =
        -(static_cast<float>(kDataLineCount - 1) * DesignReportFigure::kLineLeading);
    const int       heightOfDiagramAndText = MathUtil::javaIntCast(static_cast<double>(
        pageSize.height - (textHeight + static_cast<float>(figure.diagramHeight()))));
    ReportParagraph below;
    below.spacingAfter = static_cast<float>(heightOfDiagramAndText);
    flow.add(below);

    bool firstMotor = true;
    for (const FlightConfigurationId& fcid : rocket.getIds())
    {
        Configuration printed;
        printed.id      = fcid;
        printed.heading = strippedOfBrackets(configurationNameOf(rocket, fcid, preferences));
        if (const std::shared_ptr<const FlightData> flight =
                DesignReportSimulations::flightDataOf(document, fcid, simulationsUpdated);
            flight != nullptr)
        {
            printed.flight = flightValuesOf(*flight);
        }

        // The first motor information will get no spacing before it, while each subsequent
        // table will need a spacing of 25.
        ReportParagraph heading =
            ReportParagraph::ofText(printed.heading, ReportTextStyle::boldStyle(),
                                    firstMotor ? kFirstHeadingLeading : kHeadingLeading);
        heading.spacingAfter = kHeadingSpacingAfter;

        ReportTable parent({1.0F, 3.0F});
        parent.addCell(flightDataCell(printed.flight, texts));
        MotorTable motors     = motorTableOf(rocket, fcid, texts);
        ReportCell motorTable = ReportCell::ofTable(std::move(motors.table));
        motorTable.borderLeft = true;
        // The cell's setBorderWidthTop(0.0f) makes its borders variable: drawn inside its edge.
        motorTable.insetBorders = true;
        parent.addCell(std::move(motorTable));
        printed.motors = std::move(motors.rows);
        printed.total  = motors.total;

        // The heading with its table (OpenRocket leaves a heading alone at a page's foot:
        // DesignReport.h).
        flow.add(heading, parent);
        report.m_configurations.push_back(std::move(printed));
        firstMotor = false;
    }

    const std::span<const std::vector<PrintItem>> pages = flow.pages();
    report.m_pages.assign(pages.begin(), pages.end());
    return report;
}

}  // namespace QtRocket

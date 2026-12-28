// What the core's printed reports repeat of the GUI, held against the GUI's own (the core cannot
// include it): the pixel sizes of the component icons that the parts detail lays out
// (print/PartsDetailIconSizes.h) against the resource images, and the numbers, the texts and the
// carets of the design report (print/DesignReportPhysics.h) against those of the design view
// (figure/DesignPhysics.h) for OpenRocket's sixteen examples.

#include <cmath>
#include <optional>
#include <string>

#include <QImage>
#include <QString>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/aero/BarrowmanCalculator.h"
#include "QtRocket/aero/FlightConditions.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/gui/figure/DesignPhysics.h"
#include "QtRocket/gui/figure/RocketFigure.h"  // IWYU pragma: keep (DesignPhysics.h's QPointer)
#include "QtRocket/gui/figure/RocketInfo.h"
#include "QtRocket/gui/util/ComponentIcons.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/ThemeColors.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/print/DesignReportPhysics.h"
#include "QtRocket/print/PartsDetailIconSizes.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Geometry2D.h"
#include "goldens/GoldenExamples.h"

namespace QtRocket::Gui
{

namespace
{

/// The pixel size of the large icon file of @p kind in the light theme, which the parts detail
/// prints; nothing for the rocket, which has none.
[[nodiscard]] std::optional<PartsDetailIconSize> resourceIconSize(ComponentKind kind)
{
    const QString name = ComponentIcons::iconName(kind, ThemeColors::Theme::LIGHT);
    if (name.isEmpty())
    {
        return std::nullopt;
    }
    const QImage image(ComponentIcons::resourcePath(name, true));
    if (image.isNull())
    {
        ADD_FAILURE() << "no icon file " << name.toStdString();
        return std::nullopt;
    }
    return PartsDetailIconSize{.width = image.width(), .height = image.height()};
}

using PartsDetailIconSizesTest = Gui::Test::GuiTest;

TEST_F(PartsDetailIconSizesTest, AreTheSizesOfTheLightThemesLargeIcons)
{
    for (const ComponentKind kind : kAllComponentKinds)
    {
        const std::optional<PartsDetailIconSize> core     = partsDetailIconSize(kind);
        const std::optional<PartsDetailIconSize> resource = resourceIconSize(kind);
        EXPECT_EQ(core.has_value(), kind != ComponentKind::ROCKET) << className(kind);
        EXPECT_TRUE(core == resource)
            << className(kind) << ": " << core.value_or(PartsDetailIconSize{}).width << " x "
            << core.value_or(PartsDetailIconSize{}).height << ", the file "
            << resource.value_or(PartsDetailIconSize{}).width << " x "
            << resource.value_or(PartsDetailIconSize{}).height;
    }
}

/// The selected configuration of @p rocket with every stage active, as the design report takes it
/// (DesignReport): a copy, the design keeps its stages.
[[nodiscard]] FlightConfiguration everyStageOf(const Rocket& rocket)
{
    FlightConfiguration configuration = rocket.getSelectedConfiguration().clone();
    configuration.setAllStages();
    return configuration;
}

/// Expects the caret at @p report to stand at (@p viewX, @p viewY), or neither to be shown.
void expectSameCaret(const Point2D& report, double viewX, double viewY, const char* caret)
{
    EXPECT_EQ(std::isnan(report.x), std::isnan(viewX)) << caret;
    EXPECT_EQ(std::isnan(report.y), std::isnan(viewY)) << caret;
    if (!std::isnan(viewX) && !std::isnan(viewY))
    {
        EXPECT_EQ(report.x, viewX) << caret;
        EXPECT_EQ(report.y, viewY) << caret;
    }
}

/// Expects @p report's carets where the design view's side view has them unturned.
void expectTheViewsCarets(const DesignReportPhysics& report, const DesignPhysics::Physics& view)
{
    const DesignPhysics::CaretPositions carets =
        DesignPhysics::caretPositions(view, FigureView::SIDE, DesignReportPhysics::kCaretRotation);
    expectSameCaret(report.cgCaret, carets.cgX, carets.cgY, "CG");
    expectSameCaret(report.cpCaret, carets.cpX, carets.cpY, "CP");
}

/// Expects @p report's numbers to be those of the design view's overlay @p info.
void expectTheOverlaysNumbers(const DesignReportPhysics& report, const RocketInfo& info)
{
    EXPECT_EQ(report.mass, info.massWithMotors());
    EXPECT_EQ(report.cg, info.cg());
    EXPECT_EQ(report.cp, info.cp());
    EXPECT_EQ(report.stability, info.cp() - info.cg());
}

/// Expects @p report's texts to be those of the design view's overlay @p info.
void expectTheOverlaysTexts(const DesignReportPhysics& report, const RocketInfo& info)
{
    EXPECT_EQ(
        report.massText,
        QtStrings::toUtf8(info.getMassWithMotors(unitGroup(UnitGroupId::MASS).getDefaultUnit())));
    EXPECT_EQ(report.stabilityText, QtStrings::toUtf8(info.getStabilityCombined()));
    EXPECT_EQ(report.cgText, QtStrings::toUtf8(info.getCg()));
    EXPECT_EQ(report.cpText, QtStrings::toUtf8(info.getCp()));
}

/// The design report's physics of an example beside the design view's.
class DesignReportPhysicsExamplesTest
  : public Gui::Test::GuiTest,
    public ::testing::WithParamInterface<QtRocket::Test::GoldenExample>
{ };

TEST_P(DesignReportPhysicsExamplesTest, IsTheDesignViewsOfEveryStage)
{
    const Result<LoadedDocument> loaded = QtRocket::Test::loadSettledGoldenExample(GetParam());
    ASSERT_TRUE(loaded.has_value()) << loaded.error().toString();
    const Rocket&      rocket      = loaded->document->getRocket();
    const Preferences& preferences = QtRocket::Test::goldenExampleEnvironment().preferences();

    // Each on a configuration and with a calculator of its own.
    const FlightConfiguration reported = everyStageOf(rocket);
    const DesignReportPhysics report = DesignReportPhysics::compute(rocket, reported, preferences);

    const FlightConfiguration viewed = everyStageOf(rocket);
    FlightConditions          conditions(viewed);
    conditions.setMach(preferences.getDefaultMach());
    conditions.setAOA(0.0);
    conditions.setRollRate(0.0);
    WarningSet                   warnings;
    BarrowmanCalculator          calculator;
    RocketInfo                   info(viewed, preferences);
    const DesignPhysics::Physics view =
        DesignPhysics::computePhysics(viewed, conditions, warnings, calculator, true, info);

    EXPECT_GT(report.mass, 0.0);
    EXPECT_GT(report.cp, 0.0);
    expectTheOverlaysNumbers(report, info);
    expectTheOverlaysTexts(report, info);
    expectTheViewsCarets(report, view);
}

INSTANTIATE_TEST_SUITE_P(Examples, DesignReportPhysicsExamplesTest,
                         ::testing::ValuesIn(QtRocket::Test::goldenExamples()),
                         QtRocket::Test::goldenExampleTestName);

}  // namespace

}  // namespace QtRocket::Gui

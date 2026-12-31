#include "GuiTestSupport.h"

#include <filesystem>
#include <memory>
#include <utility>
#include <vector>

#include <QApplication>
#include <QClipboard>
#include <QFont>
#include <QGuiApplication>
#include <QMimeData>
#include <QPalette>
#include <QString>
#include <QStringList>
#include <QStyle>
#include <QStyleFactory>
#include <QWidget>
#include <Qt>

#include <gtest/gtest-spi.h>
#include <gtest/gtest.h>

#include "QtRocket/document/ComponentCopy.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/document/SimulationCopy.h"
#include "QtRocket/gui/main/OpenRocketClipboard.h"
#include "QtRocket/gui/util/ColorSchemeRequest.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/Error.h"
#include "RecordingGuardHook.h"
#include "ScopedApplicationPalette.h"
#include "TestTempDir.h"

// The checks of the fixture GuiTest, each made to fail once with GoogleTest's own failure capture
// (EXPECT_NONFATAL_FAILURE): a check that could never fail would let every leaking test pass.

namespace QtRocket::Gui::Test
{

namespace
{

/// A GuiTest run by hand, its SetUp() and TearDown() around one scenario.
class GuiTestProbe : public GuiTest
{
public:
    void runSetUp() { SetUp(); }
    void runTearDown() { TearDown(); }

private:
    void TestBody() override { }
};

TEST(GuiTest, PassesATestThatLeavesNothingBehind)
{
    GuiTestProbe probe;
    probe.runSetUp();
    {
        const QWidget window;
    }
    probe.runTearDown();
}

TEST(GuiTest, ForgetsTheFailuresThatATestReported)
{
    // Before a test, as one without the fixture may have reported some, and after it.
    const RecordingGuardHook hook;
    Guard::reportErrorCondition(QStringLiteral("a test before"));
    GuiTestProbe probe;
    probe.runSetUp();
    EXPECT_TRUE(Guard::recentFailures().empty());
    Guard::reportErrorCondition(QStringLiteral("this test"));
    EXPECT_EQ(Guard::recentFailures().size(), 1U);
    probe.runTearDown();
    EXPECT_TRUE(Guard::recentFailures().empty());
}

TEST(GuiTest, FailsATestThatLeavesATopLevelWidgetBehind)
{
    EXPECT_NONFATAL_FAILURE(
        {
            GuiTestProbe probe;
            probe.runSetUp();
            QWidget window;
            window.setObjectName(QStringLiteral("leftOver"));
            window.setWindowTitle(QStringLiteral("Rocket"));
            probe.runTearDown();
        },
        "the test left a top-level widget behind: QWidget 'leftOver' titled 'Rocket'");
}

TEST(GuiTest, FailsATestThatLeavesDataOnTheClipboardAndClearsIt)
{
    EXPECT_NONFATAL_FAILURE(
        {
            GuiTestProbe probe;
            probe.runSetUp();
            QGuiApplication::clipboard()->setText(QStringLiteral("Nose cone"));
            probe.runTearDown();
        },
        "the test left data on the clipboard: text/plain");
    const QMimeData* data = QGuiApplication::clipboard()->mimeData();
    EXPECT_TRUE(data == nullptr || data->formats().isEmpty());
}

TEST(GuiTest, FailsATestThatLeavesComponentsOnTheApplicationsClipboardAndClearsIt)
{
    const std::unique_ptr<OpenRocketDocument> document =
        OpenRocketDocumentFactory::createNewRocket();
    EXPECT_NONFATAL_FAILURE(
        {
            GuiTestProbe probe;
            probe.runSetUp();
            Result<ComponentCopy> copy = ComponentCopy::copyOf(
                *document, std::vector<const RocketComponent*>{&document->getRocket().getChild(0)});
            if (copy.has_value())
            {
                OpenRocketClipboard::instance().setComponents(std::move(*copy));
            }
            probe.runTearDown();
        },
        "the test left components or simulations on the application's clipboard");
    EXPECT_TRUE(OpenRocketClipboard::instance().isEmpty());
}

TEST(GuiTest, FailsATestThatLeavesSimulationsOnTheApplicationsClipboardAndClearsIt)
{
    const std::unique_ptr<OpenRocketDocument> document =
        OpenRocketDocumentFactory::createNewRocket();
    const Simulation simulation(document.get(), document->getRocket());
    EXPECT_NONFATAL_FAILURE(
        {
            GuiTestProbe probe;
            probe.runSetUp();
            OpenRocketClipboard::instance().setSimulations(SimulationCopy::copyOf({&simulation}));
            probe.runTearDown();
        },
        "the test left components or simulations on the application's clipboard");
    EXPECT_TRUE(OpenRocketClipboard::instance().isEmpty());
}

TEST(GuiTest, FailsATestThatChangesADefaultUnit)
{
    EXPECT_NONFATAL_FAILURE(
        {
            GuiTestProbe probe;
            probe.runSetUp();
            UnitGroup& length = unitGroup(UnitGroupId::LENGTH);
            length.setDefaultUnit(length.getDefaultUnitIndex() == 0 ? 1 : 0);
            probe.runTearDown();
        },
        "the test changed the default unit of LENGTH");
}

TEST(GuiTest, PutsTheDefaultUnitsBack)
{
    int defaultLength = 0;
    {
        // The fixture's DefaultUnitsGuard puts the defaults in place now and when the fixture ends.
        const GuiTestProbe probe;
        defaultLength = unitGroup(UnitGroupId::LENGTH).getDefaultUnitIndex();
        unitGroup(UnitGroupId::LENGTH).setDefaultUnit(defaultLength == 0 ? 1 : 0);
    }
    EXPECT_EQ(unitGroup(UnitGroupId::LENGTH).getDefaultUnitIndex(), defaultLength);
}

TEST(GuiTest, FailsATestThatChangesTheCurrentDirectoryAndChangesItBack)
{
    const std::filesystem::path current = std::filesystem::current_path();
    EXPECT_NONFATAL_FAILURE(
        {
            const QtRocket::Test::TempDir directory;
            GuiTestProbe                  probe;
            probe.runSetUp();
            std::filesystem::current_path(directory.path());
            probe.runTearDown();
        },
        "the test changed the current directory to ");
    EXPECT_EQ(std::filesystem::current_path(), current);
}

TEST(GuiTest, FailsATestThatChangesTheApplicationPaletteAndPutsItBack)
{
    const QPalette palette = QGuiApplication::palette();
    EXPECT_NONFATAL_FAILURE(
        {
            GuiTestProbe probe;
            probe.runSetUp();
            QApplication::setPalette(ScopedApplicationPalette::dark());
            probe.runTearDown();
        },
        "the test changed the application's palette");
    EXPECT_EQ(QGuiApplication::palette(), palette);
}

/// A style of the platform's other than the application's: "Windows", which every Qt build has,
/// unless the application's is that one (then "Fusion").
[[nodiscard]] QString anotherStyle()
{
    const QString current = QApplication::style()->name();
    return current.compare(QStringLiteral("Windows"), Qt::CaseInsensitive) == 0
               ? QStringLiteral("Fusion")
               : QStringLiteral("Windows");
}

TEST(GuiTest, FailsATestThatChangesTheApplicationsStyleAndPutsItBack)
{
    // Milestone 5's theme seam (O-M5-14): only ApplicationThemeTests apply a theme, and they put
    // the style back.
    const QString style   = QApplication::style()->name();
    const QString another = anotherStyle();
    ASSERT_TRUE(QStyleFactory::keys().contains(another, Qt::CaseInsensitive));
    EXPECT_NONFATAL_FAILURE(
        {
            GuiTestProbe probe;
            probe.runSetUp();
            QApplication::setStyle(another);
            probe.runTearDown();
        },
        "the test changed the application's widget style to ");
    EXPECT_EQ(QApplication::style()->name(), style);
}

TEST(GuiTest, FailsATestThatChangesTheApplicationsFontAndPutsItBack)
{
    const QFont font = QGuiApplication::font();
    EXPECT_NONFATAL_FAILURE(
        {
            GuiTestProbe probe;
            probe.runSetUp();
            QFont larger = QGuiApplication::font();
            larger.setPointSizeF(larger.pointSizeF() + 4.0);
            QApplication::setFont(larger);
            probe.runTearDown();
        },
        "the test changed the application's font to ");
    EXPECT_EQ(QGuiApplication::font(), font);
}

TEST(GuiTest, FailsATestThatLeavesAColourSchemeRequestBehindAndWithdrawsIt)
{
    // Offscreen the platform ignores the request (QStyleHints::colorScheme() stays as it was),
    // so the fixture checks the one QtRocket makes through its seam.
    ASSERT_EQ(ColorSchemeRequest::requested(), Qt::ColorScheme::Unknown);
    EXPECT_NONFATAL_FAILURE(
        {
            GuiTestProbe probe;
            probe.runSetUp();
            ColorSchemeRequest::request(Qt::ColorScheme::Dark);
            probe.runTearDown();
        },
        "the test left a colour-scheme request behind: Dark");
    EXPECT_EQ(ColorSchemeRequest::requested(), Qt::ColorScheme::Unknown);
}

TEST(GuiTest, PassesATestThatWithdrawsItsColourSchemeRequest)
{
    GuiTestProbe probe;
    probe.runSetUp();
    ColorSchemeRequest::request(Qt::ColorScheme::Light);
    EXPECT_EQ(ColorSchemeRequest::requested(), Qt::ColorScheme::Light);
    ColorSchemeRequest::request(Qt::ColorScheme::Unknown);
    probe.runTearDown();
}

TEST(GuiTest, PassesATestWhoseScopedPaletteEndsInIt)
{
    GuiTestProbe probe;
    probe.runSetUp();
    {
        const ScopedApplicationPalette dark(ScopedApplicationPalette::dark());
        EXPECT_EQ(QGuiApplication::palette().color(QPalette::Window),
                  ScopedApplicationPalette::dark().color(QPalette::Window));
    }
    probe.runTearDown();
}

}  // namespace

}  // namespace QtRocket::Gui::Test

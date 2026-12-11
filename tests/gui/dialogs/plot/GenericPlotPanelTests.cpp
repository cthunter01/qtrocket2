// The plot configuration panel generic over the kind of data type (GenericPlotPanel, through
// TypedPlotPanel; Java's PlotPanel<T, B, G, C, S>) over a kind of the tests' own (FakeDataType,
// told by FakeDataTypeAdapter) and a PlotConfiguration of it: the rows are added, removed and
// edited (type, unit, axis), the type combo boxes show the kind's groups and texts, and what
// Milestone 7's component analysis panel needs of the base works (no X axis line, rows of its own
// with a widget on their first line, its listeners after the panel's). PlotPanelTests.cpp has the
// flight data types' panel, as OpenRocket's.

#include "QtRocket/gui/dialogs/plot/GenericPlotPanel.h"

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include <QAction>
#include <QComboBox>
#include <QCoreApplication>
#include <QEvent>
#include <QMenu>
#include <QPoint>
#include <QPushButton>
#include <QSignalSpy>
#include <QString>
#include <QTest>
#include <QVBoxLayout>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/dialogs/plot/PlotPanel.h"
#include "QtRocket/gui/dialogs/plot/PlotTypeSelector.h"
#include "QtRocket/gui/dialogs/plot/TypedPlotPanel.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/widgets/DataTypeComboBox.h"
#include "QtRocket/gui/widgets/UnitSelector.h"
#include "QtRocket/plot/PlotConfiguration.h"
#include "QtRocket/plot/SimulationPlotConfiguration.h"
#include "QtRocket/simulation/DataBranch.h"
#include "QtRocket/simulation/DataType.h"
#include "QtRocket/simulation/FlightDataType.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "TestGuiServices.h"
#include "widgets/FakeDataType.h"
#include "widgets/FakeDataTypeAdapter.h"
#include "widgets/WidgetTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using GenericPlotPanelTest = Gui::Test::GuiTest;
using Gui::Test::FakeDataType;
using Gui::Test::FakeDataTypeAdapter;
using Gui::Test::fakeType;
using Gui::Test::fakeTypes;

/// A plot configuration of the fake kind.
using FakeConfiguration = PlotConfiguration<FakeDataType, DataBranch<FakeDataType>>;

[[nodiscard]] const FakeDataType& span()
{
    return fakeType("Span");
}
[[nodiscard]] const FakeDataType& chord()
{
    return fakeType("Chord");
}
[[nodiscard]] const FakeDataType& sweep()
{
    return fakeType("<html>Sweep<sup>2</sup></html>");
}
[[nodiscard]] const FakeDataType& speed()
{
    return fakeType("Speed");
}

/// The presets: "Spans" (the span over the chord, on the left), "Speeds" (the speed over the span
/// in km/h, on the right: the panel chooses it in the default units), then "Custom".
[[nodiscard]] std::vector<FakeConfiguration> fakePresets()
{
    FakeConfiguration spans("Spans", chord());
    spans.addPlotDataType(span(), 0);
    FakeConfiguration speeds("Speeds", span());
    speeds.addPlotDataType(speed(), 1);
    const Unit* kmh = unitGroup(UnitGroupId::VELOCITY).getUnit("km/h");
    QTROCKET_ASSERT(kmh != nullptr);
    speeds.setPlotDataUnit(0, *kmh);
    return {spans, speeds,
            FakeConfiguration(std::string(GenericPlotPanel::kCustomName),
                              std::string(GenericPlotPanel::kCustomNameKey), chord())};
}

/// A row of its own, as the component analysis' (Java's CAPlotTypeSelector): made without the
/// remove button, a "Select components" button on its first line, then the remove button.
class ComponentRow final : public PlotTypeSelector
{
public:
    ComponentRow(std::size_t index, const DataType& type, const Unit& unit, int axis,
                 const GenericPlotPanel::DataTypes& types, QWidget* parent)
      : PlotTypeSelector(index, type, &unit, axis, FakeDataTypeAdapter::instance(), types, false,
                         parent),
        m_componentsButton(makeChild<QPushButton>(this, QStringLiteral("Select components")))
    {
        m_componentsButton->setObjectName(QStringLiteral("componentsButton"));
        addFirstLineWidget(m_componentsButton);
        addRemoveButton();
    }

    [[nodiscard]] QPushButton& componentsButton() const noexcept { return *m_componentsButton; }

    /// addFirstLineWidget() once the remove button is on the line.
    void addAnotherWidget() { addFirstLineWidget(makeChild<QWidget>(this)); }

private:
    QPushButton* m_componentsButton;
};

/// The panel over the fake kind: TypedPlotPanel<FakeConfiguration> with the X and Y types given,
/// fakePresets(), and rows of its own (ComponentRow) when asked, whose button clicks it records
/// (unless it is modifying), as the component analysis panel's listeners do.
class FakePlotPanel final : public TypedPlotPanel<FakeConfiguration>
{
public:
    struct Setup
    {
        XAxisLine xAxisLine = XAxisLine::SHOWN;
        DataTypes typesX    = fakeTypes();
        DataTypes typesY    = fakeTypes();
        bool      componentRows{false};
        Extras    extras{};
    };

    FakePlotPanel(const GuiServices& services, const FakeConfiguration& start, Setup setup,
                  QWidget* parent)
      : TypedPlotPanel(DeferredBuild{}, services, FakeDataTypeAdapter::instance(), setup.xAxisLine,
                       std::move(setup.typesX), std::move(setup.typesY), fakePresets(), start,
                       parent),
        m_componentRows(setup.componentRows)
    {
        build(setup.extras);
        updatePlots();
    }

    /// The component analysis panel's setXAxis(): the domain, then "Custom" (unless modifying).
    void setXAxis(const FakeDataType& type)
    {
        if (isModifying())
        {
            return;
        }
        configuration().setDomainAxisType(type);
        setToCustom();
    }

    [[nodiscard]] const std::vector<std::size_t>& componentClicks() const noexcept
    {
        return m_componentClicks;
    }

    [[nodiscard]] ComponentRow& componentRow(std::size_t index) const
    {
        auto* row = dynamic_cast<ComponentRow*>(&selector(index));
        QTROCKET_ASSERT(row != nullptr);
        return *row;
    }

protected:
    [[nodiscard]] PlotTypeSelector* createSelector(std::size_t index, const DataType& type,
                                                   const Unit& unit, int axis,
                                                   QWidget* parent) override
    {
        if (!m_componentRows)
        {
            return TypedPlotPanel::createSelector(index, type, unit, axis, parent);
        }
        return makeChild<ComponentRow>(parent, index, type, unit, axis, typesY());
    }

    void addSelectionListeners(PlotTypeSelector& selector, std::size_t index) override
    {
        TypedPlotPanel::addSelectionListeners(selector, index);
        if (const auto* row = dynamic_cast<const ComponentRow*>(&selector); row != nullptr)
        {
            connect(&row->componentsButton(), &QPushButton::clicked, row, [this, index] {
                if (!isModifying())
                {
                    m_componentClicks.push_back(index);
                }
            });
        }
    }

private:
    bool                     m_componentRows;
    std::vector<std::size_t> m_componentClicks;
};

/// A panel of the fake kind starting from @p start, its rows shown.
class FakePanel
{
public:
    explicit FakePanel(const FakeConfiguration& start, FakePlotPanel::Setup setup = {})
      : m_panel(m_services.services(), start, std::move(setup), nullptr)
    {
    }
    FakePanel() : FakePanel(fakePresets().front()) { }

    [[nodiscard]] Gui::Test::TestGuiServices& services() noexcept { return m_services; }
    [[nodiscard]] FakePlotPanel&              panel() noexcept { return m_panel; }

    /// The configuration's name and rows, "<type> [<unit>] @<axis>" each.
    [[nodiscard]] std::string configuration() const
    {
        const FakeConfiguration& configuration = m_panel.getConfiguration();
        std::string              text = configuration.getName() + " over " +
                                        configuration.getDomainAxisType().getName() + " [" +
                                        configuration.getDomainAxisUnit().getUnit() + "]:";
        for (std::size_t i = 0; i < configuration.getDataCount(); ++i)
        {
            text += " " + configuration.getType(i).getName() + " [" +
                    configuration.getUnit(i).getUnit() + "] @" +
                    std::to_string(configuration.getAxis(i));
        }
        return text;
    }

    /// The rows shown, "<shown type> [<unit>] <axis box's text>" each.
    [[nodiscard]] std::string rows() const
    {
        std::string text;
        for (std::size_t i = 0; i < m_panel.selectorCount(); ++i)
        {
            const PlotTypeSelector& row = m_panel.selector(i);
            text += (i == 0 ? "" : " | ") + QtStrings::toUtf8(row.typeSelector().shownText()) +
                    " [" + row.selectedUnit().getUnit() + "] " +
                    QtStrings::toUtf8(row.axisSelector().currentText());
        }
        return text;
    }

private:
    Gui::Test::TestGuiServices m_services;
    FakePlotPanel              m_panel;
};

/// The texts of @p combo's items.
[[nodiscard]] std::vector<std::string> fakeComboItems(const QComboBox& combo)
{
    std::vector<std::string> texts;
    texts.reserve(static_cast<std::size_t>(combo.count()));
    for (int index = 0; index < combo.count(); ++index)
    {
        texts.push_back(QtStrings::toUtf8(combo.itemText(index)));
    }
    return texts;
}

/// The items of the submenu of the fake group @p group of @p combo's popup.
[[nodiscard]] std::vector<std::string> fakeGroupItems(const DataTypeComboBox& combo,
                                                      std::size_t             group)
{
    std::vector<std::string> texts;
    for (const QAction* action : combo.groupMenu(group).actions())
    {
        texts.push_back(QtStrings::toUtf8(action->text()));
    }
    return texts;
}

/// The horizontal gap from @p left's right edge to @p right's left edge, in @p frame.
[[nodiscard]] int fakeRowGap(const QWidget& frame, const QWidget& left, const QWidget& right)
{
    return right.mapTo(&frame, QPoint(0, 0)).x() -
           (left.mapTo(&frame, QPoint(0, 0)).x() + left.width());
}

/// Removes the first row of @p panel @p count times (its remove button).
void removeFirstRows(const FakePlotPanel& panel, std::size_t count)
{
    for (std::size_t i = 0; i < count; ++i)
    {
        QTest::mouseClick(&panel.selector(0).removeButton(), Qt::LeftButton);
    }
}

TEST_F(GenericPlotPanelTest, TheControlsShowTheKindsTypesAndPresets)
{
    FakePanel        panel;
    const QComboBox& presets = panel.panel().configurationSelector();
    EXPECT_EQ(fakeComboItems(presets), (std::vector<std::string>{"Spans", "Speeds", "Custom"}));
    EXPECT_EQ(presets.currentIndex(), 0);
    EXPECT_EQ(panel.panel().customIndex(), 2U);
    EXPECT_EQ(panel.panel().presets().size(), 3U);
    EXPECT_EQ(&panel.panel().adapter(), &FakeDataTypeAdapter::instance());
    EXPECT_EQ(panel.configuration(), "Spans over Chord [cm]: Span [cm] @0");
    EXPECT_EQ(panel.rows(), "Span [cm] Left");

    // The X axis line: the domain type by the adapter's text, the unit of its group.
    ASSERT_TRUE(panel.panel().hasXAxisLine());
    const DataTypeComboBox& domain = panel.panel().domainTypeSelector();
    EXPECT_EQ(domain.selectedDataType(), &chord());
    EXPECT_EQ(fakeComboItems(domain),
              (std::vector<std::string>{"Speed", "Chord", "Sweep2", "Span"}));
    EXPECT_EQ(&panel.panel().domainUnitSelector().getUnitGroup(), &chord().getUnitGroup());

    // A row's type combo box: the kind's types and groups, the type of the row selected.
    const PlotTypeSelector& row = panel.panel().selector(0);
    EXPECT_EQ(row.selectedDataType(), &span());
    EXPECT_EQ(&row.typeSelector().adapter(), &FakeDataTypeAdapter::instance());
    EXPECT_EQ(row.typeSelector().toolTip(), QStringLiteral("Span"));
    EXPECT_EQ(row.typeSelector().groupMenu(Gui::Test::kFakeLengths).title(),
              QStringLiteral("Lengths"));
    EXPECT_EQ(row.typeSelector().groupMenu(Gui::Test::kFakeSpeeds).title(),
              QStringLiteral("Speeds"));
}

TEST_F(GenericPlotPanelTest, ARowsTypeComboBoxGroupsTheKindsTypes)
{
    QWidget                          window;
    const Gui::Test::TestGuiServices services;
    auto* panel  = makeChild<FakePlotPanel>(&window, services.services(), fakePresets().front(),
                                            FakePlotPanel::Setup{});
    auto* layout = makeChild<QVBoxLayout>(&window);
    layout->addWidget(panel);
    layout->activate();
    ASSERT_TRUE(Gui::Test::showActive(window));
    DataTypeComboBox&                       combo = panel->selector(0).typeSelector();
    const Gui::Test::OffscreenPopupWarnings warnings;
    combo.showPopup();
    EXPECT_EQ(fakeGroupItems(combo, Gui::Test::kFakeLengths),
              (std::vector<std::string>{"Chord", "Span"}));
    EXPECT_EQ(fakeGroupItems(combo, Gui::Test::kFakeSpeeds),
              (std::vector<std::string>{"Speed", "Sweep2"}));
    EXPECT_TRUE(combo.groupMenu(Gui::Test::kFakeLengths).menuAction()->isChecked());
    EXPECT_FALSE(combo.groupMenu(Gui::Test::kFakeUnused).menuAction()->isVisible());

    // Choosing Sweep2 in the popup sets the row's type and its unit group.
    combo.groupMenu(Gui::Test::kFakeSpeeds).actions().at(1)->trigger();
    EXPECT_FALSE(combo.popupMenu().isVisible());
    EXPECT_EQ(&panel->getConfiguration().getType(0), &sweep());
    EXPECT_EQ(&panel->selector(0).unitSelector().getUnitGroup(), &sweep().getUnitGroup());
    EXPECT_EQ(panel->getConfiguration().getName(), "Custom");
}

TEST_F(GenericPlotPanelTest, NewYAxisPlotTypeAddsTheFirstTypeNotInUseAndRemoveRemoves)
{
    FakePanel panel;
    QTest::mouseClick(&panel.panel().newYAxisButton(), Qt::LeftButton);
    // Span is in use (a row's) and so is Chord (the X type, the adapter's equals()): Sweep.
    EXPECT_EQ(panel.configuration(),
              "Custom over Chord [cm]: Span [cm] @0 <html>Sweep<sup>2</sup></html> [m/s] @-1");
    EXPECT_EQ(panel.panel().getConfiguration().getNameKey(), "simplotpanel.CUSTOM");
    EXPECT_EQ(panel.panel().configurationSelector().currentIndex(), 2);
    EXPECT_EQ(panel.rows(), "Span [cm] Left | Sweep2 [m/s] Auto");
    panel.panel().newYAxisPlotType();
    panel.panel().newYAxisPlotType();
    // Every type in use: the first Y type (Span).
    EXPECT_EQ(panel.rows(),
              "Span [cm] Left | Sweep2 [m/s] Auto | Speed [m/s] Auto | Span [cm] Auto");
    EXPECT_TRUE(panel.services().prompts().prompts().empty());

    QTest::mouseClick(&panel.panel().selector(0).removeButton(), Qt::LeftButton);
    EXPECT_EQ(panel.rows(), "Sweep2 [m/s] Auto | Speed [m/s] Auto | Span [cm] Auto");
    removeFirstRows(panel.panel(), 3);
    EXPECT_EQ(panel.configuration(), "Custom over Chord [cm]:");
    EXPECT_EQ(panel.panel().selectorCount(), 0U);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    EXPECT_TRUE(panel.panel().typeSelectorPanel().findChildren<PlotTypeSelector*>().isEmpty());
}

TEST_F(GenericPlotPanelTest, ARowsUnitAndAxisSetTheRowItsTypeMakesItCustom)
{
    FakePanel               panel;
    const PlotTypeSelector& row    = panel.panel().selector(0);
    const Unit*             metres = span().getUnitGroup().getUnit("m");
    ASSERT_NE(metres, nullptr);
    row.unitSelector().setSelectedUnit(*metres);
    row.axisSelector().setCurrentIndex(2);
    EXPECT_EQ(panel.configuration(), "Spans over Chord [cm]: Span [m] @1");
    EXPECT_EQ(panel.panel().configurationSelector().currentIndex(), 0);

    // Another type of the same unit group keeps the unit; another group gives its default unit.
    row.typeSelector().setSelectedType(&chord());
    EXPECT_EQ(panel.configuration(), "Custom over Chord [cm]: Chord [m] @1");
    row.typeSelector().setSelectedType(&speed());
    EXPECT_EQ(panel.configuration(), "Custom over Chord [cm]: Speed [m/s] @1");
    EXPECT_EQ(&row.unitSelector().getUnitGroup(), &speed().getUnitGroup());
    EXPECT_EQ(panel.panel().configurationSelector().currentIndex(), 2);
}

TEST_F(GenericPlotPanelTest, TheXAxisTypeMakesTheConfigurationCustomItsUnitDoesNot)
{
    FakePanel   panel;
    const Unit* mm = chord().getUnitGroup().getUnit("mm");
    ASSERT_NE(mm, nullptr);
    panel.panel().domainUnitSelector().setSelectedUnit(*mm);
    EXPECT_EQ(panel.configuration(), "Spans over Chord [mm]: Span [cm] @0");
    panel.panel().domainTypeSelector().setSelectedType(&speed());
    EXPECT_EQ(panel.configuration(), "Custom over Speed [m/s]: Span [cm] @0");
    EXPECT_EQ(&panel.panel().domainUnitSelector().getUnitGroup(), &speed().getUnitGroup());
    EXPECT_EQ(panel.panel().configurationSelector().currentIndex(), 2);
}

TEST_F(GenericPlotPanelTest, ChoosingAPresetCopiesItInTheDefaultUnits)
{
    FakePanel        panel;
    const QSignalSpy changed(&panel.panel(), &GenericPlotPanel::configurationChanged);
    panel.panel().configurationSelector().setCurrentIndex(1);
    EXPECT_EQ(changed.count(), 1);
    EXPECT_EQ(panel.configuration(), "Speeds over Span [cm]: Speed [m/s] @1");
    EXPECT_EQ(panel.rows(), "Speed [m/s] Right");
    EXPECT_EQ(panel.panel().domainTypeSelector().selectedDataType(), &span());
    // "Custom" changes nothing.
    panel.panel().configurationSelector().setCurrentIndex(2);
    EXPECT_EQ(panel.configuration(), "Speeds over Span [cm]: Speed [m/s] @1");
    EXPECT_EQ(changed.count(), 1);
}

TEST_F(GenericPlotPanelTest, ThePanelDropsTheTypesItDoesNotOffer)
{
    // setConfiguration() (Java's): the domain becomes the first X type unless the adapter finds
    // it among them, rows of other types go, and the name becomes "Custom".
    FakeConfiguration foreign("Spans", speed());
    foreign.addPlotDataType(Gui::Test::fakeSpanInCapitals(), 0);
    foreign.addPlotDataType(sweep(), 1);
    FakePanel panel(foreign, {.typesX = {&chord(), &span()}, .typesY = {&span(), &speed()}});
    EXPECT_EQ(panel.configuration(), "Custom over Chord [cm]: SPAN [cm] @0");
    EXPECT_EQ(panel.panel().configurationSelector().currentIndex(), 2);
    EXPECT_EQ(fakeComboItems(panel.panel().domainTypeSelector()),
              (std::vector<std::string>{"Chord", "Span"}));

    // Types the panel offers stay, and the name with them.
    FakeConfiguration offered("Spans", span());
    offered.addPlotDataType(speed(), 0);
    const QSignalSpy changed(&panel.panel(), &GenericPlotPanel::configurationChanged);
    panel.panel().setConfiguration(offered);
    EXPECT_EQ(changed.count(), 1);
    EXPECT_EQ(panel.configuration(), "Spans over Span [cm]: Speed [m/s] @0");
}

TEST_F(GenericPlotPanelTest, APanelWithoutTheXAxisLineAsTheComponentAnalysis)
{
    // Java's CAPlotPanel overrides addXAxisSelector() to add nothing: one X type, set by its
    // dialog (setXAxis()).
    FakePanel panel(fakePresets().front(),
                    {.xAxisLine = GenericPlotPanel::XAxisLine::NONE, .typesX = {&chord()}});
    EXPECT_FALSE(panel.panel().hasXAxisLine());
    EXPECT_EQ(panel.panel().findChild<QWidget*>(QStringLiteral("xAxisLine")), nullptr);
    EXPECT_EQ(panel.panel().findChild<DataTypeComboBox*>(QStringLiteral("domainTypeSelector")),
              nullptr);
    EXPECT_THROW(static_cast<void>(panel.panel().domainTypeSelector()), BugError);
    EXPECT_THROW(static_cast<void>(panel.panel().domainUnitSelector()), BugError);
    EXPECT_EQ(panel.configuration(), "Spans over Chord [cm]: Span [cm] @0");
    EXPECT_EQ(panel.rows(), "Span [cm] Left");

    panel.panel().setXAxis(span());
    EXPECT_EQ(panel.configuration(), "Custom over Span [cm]: Span [cm] @0");
    EXPECT_EQ(panel.panel().configurationSelector().currentIndex(), 2);
    panel.panel().updatePlots();
    EXPECT_EQ(panel.rows(), "Span [cm] Left");

    // Extra X widgets need the X axis line.
    const Gui::Test::TestGuiServices services;
    QWidget                          extra;
    EXPECT_THROW(FakePlotPanel(services.services(), fakePresets().front(),
                               {.xAxisLine = GenericPlotPanel::XAxisLine::NONE,
                                .extras    = {.xWidgets = {&extra}, .yWidgets = {}}},
                               nullptr),
                 BugError);
}

TEST_F(GenericPlotPanelTest, RowsOfTheSubclassesOwnWithAWidgetOnTheirFirstLine)
{
    // Java's CAPlotTypeSelector: made without the remove button, its panel "gapleft para,
    // gapright para" after the axis box, then the remove button; the panel's listeners are
    // connected first, its own after them.
    FakeConfiguration twoRows("Two rows", chord());
    twoRows.addPlotDataType(span(), 0);
    twoRows.addPlotDataType(sweep(), -1);
    QWidget                          window;
    const Gui::Test::TestGuiServices services;
    auto* panel  = makeChild<FakePlotPanel>(&window, services.services(), twoRows,
                                            FakePlotPanel::Setup{.componentRows = true});
    auto* layout = makeChild<QVBoxLayout>(&window);
    layout->addWidget(panel);
    layout->activate();
    ASSERT_TRUE(Gui::Test::showActive(window));
    ASSERT_EQ(panel->selectorCount(), 2U);
    const ComponentRow& row = panel->componentRow(1);
    EXPECT_EQ(fakeRowGap(row, row.axisSelector(), row.componentsButton()),
              PlotTypeSelector::kRelatedGap + PlotTypeSelector::kParagraphGap);
    EXPECT_EQ(fakeRowGap(row, row.componentsButton(), row.removeButton()),
              PlotTypeSelector::kParagraphGap + PlotTypeSelector::kRelatedGap);
    EXPECT_FALSE(row.removeButton().isHidden());
    EXPECT_EQ(row.componentsButton().mapTo(&row, QPoint(0, 0)).y(), 0);

    row.componentsButton().click();
    EXPECT_EQ(panel->componentClicks(), (std::vector<std::size_t>{1}));
    panel->componentRow(0).removeButton().click();
    EXPECT_EQ(panel->selectorCount(), 1U);
    EXPECT_EQ(&panel->getConfiguration().getType(0), &sweep());
    EXPECT_EQ(panel->getConfiguration().getName(), "Custom");
    EXPECT_THROW(panel->componentRow(0).addAnotherWidget(), BugError);
}

TEST_F(GenericPlotPanelTest, ATypeOfAnotherKindIsRefused)
{
    const Gui::Test::TestGuiServices services;
    // The fake panel's adapter refuses a flight data type, and the flight data types' panel a
    // fake one.
    const FlightDataType& altitude = FlightDataType::builtin(FlightDataTypeId::TYPE_ALTITUDE);
    EXPECT_THROW(FakePlotPanel(services.services(), fakePresets().front(),
                               {.typesY = {&span(), &altitude}}, nullptr),
                 BugError);
    EXPECT_THROW(PlotPanel(services.services(), fakeTypes(), fakeTypes(),
                           {SimulationPlotConfiguration::customConfiguration()},
                           SimulationPlotConfiguration::customConfiguration()),
                 BugError);
}

}  // namespace

}  // namespace QtRocket::Gui

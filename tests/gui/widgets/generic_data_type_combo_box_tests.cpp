// The combo box of a data type over a kind of data type of the tests' own (FakeDataType, told by
// FakeDataTypeAdapter), neither the flight data types (DataTypeComboBoxTests.cpp) nor the
// component analysis types: its items, groups, texts, search and selection come from the adapter
// (Java: GroupableAndSearchableComboBox<G, T> with an overridden getDisplayString(), as
// CAPlotTypeSelector has it), and the flight data types' conveniences refuse it.

#include <cstddef>
#include <string>
#include <tuple>
#include <vector>

#include <QAction>
#include <QLineEdit>
#include <QListWidget>
#include <QListWidgetItem>
#include <QMenu>
#include <QSignalSpy>
#include <QString>
#include <QTest>
#include <QWidget>

#include <gtest/gtest.h>

#include "FakeDataType.h"
#include "FakeDataTypeAdapter.h"
#include "GuiTestSupport.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/widgets/DataTypeComboBox.h"
#include "QtRocket/gui/widgets/GroupedSearchPopup.h"
#include "QtRocket/simulation/DataType.h"
#include "QtRocket/simulation/FlightDataType.h"
#include "QtRocket/simulation/FlightDataTypeGroup.h"
#include "QtRocket/util/BugError.h"
#include "WidgetTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using DataTypeComboBoxKindTest = Gui::Test::GuiTest;
using Gui::Test::FakeDataTypeAdapter;
using Gui::Test::fakeType;
using Gui::Test::fakeTypes;

/// The items of @p combo.
[[nodiscard]] std::vector<std::string> kindItemTexts(const DataTypeComboBox& combo)
{
    std::vector<std::string> texts;
    texts.reserve(static_cast<std::size_t>(combo.count()));
    for (int index = 0; index < combo.count(); ++index)
    {
        texts.push_back(QtStrings::toUtf8(combo.itemText(index)));
    }
    return texts;
}

/// Each group submenu of @p combo's popup: "<title>[ (checked)][ hidden]: <items>", "[x] " before
/// a checked item.
[[nodiscard]] std::vector<std::string> kindGroupLines(const DataTypeComboBox& combo)
{
    std::vector<std::string> lines;
    for (std::size_t group = 0; group < 3; ++group)
    {
        const QMenu& menu = combo.groupMenu(group);
        QString      line = menu.title();
        line += menu.menuAction()->isChecked() ? QStringLiteral(" (checked)") : QString();
        line += menu.menuAction()->isVisible() ? QString() : QStringLiteral(" hidden");
        QString separator = QStringLiteral(": ");
        for (const QAction* item : menu.actions())
        {
            line +=
                separator + (item->isChecked() ? QStringLiteral("[x] ") : QString()) + item->text();
            separator = QStringLiteral(" | ");
        }
        lines.push_back(QtStrings::toUtf8(line));
    }
    return lines;
}

/// The rows of @p combo's search list.
[[nodiscard]] std::vector<std::string> kindSearchRows(const DataTypeComboBox& combo)
{
    std::vector<std::string> rows;
    rows.reserve(static_cast<std::size_t>(combo.searchList().count()));
    for (int row = 0; row < combo.searchList().count(); ++row)
    {
        rows.push_back(QtStrings::toUtf8(combo.searchList().item(row)->text()));
    }
    return rows;
}

/// A shown, active window holding a combo box of the fake types.
class KindWindow
{
public:
    KindWindow()
      : m_combo(
            makeChild<DataTypeComboBox>(&m_window, FakeDataTypeAdapter::instance(), fakeTypes())),
        m_active(Gui::Test::showActiveWith(m_window, {m_combo}))
    {
    }

    [[nodiscard]] bool              isActive() const noexcept { return m_active; }
    [[nodiscard]] DataTypeComboBox& combo() const noexcept { return *m_combo; }

private:
    QWidget           m_window;
    DataTypeComboBox* m_combo{nullptr};
    bool              m_active{false};
};

TEST_F(DataTypeComboBoxKindTest, TheItemsAreTheAdaptersTextsInTheOrderOfTheHashCodes)
{
    // Java's model: a HashSet, iterated in the order of the hash codes' buckets (Speed 0, Chord 1,
    // Sweep 2, Span 3); each item shown by the adapter's text (the name without its tags).
    const DataTypeComboBox combo(FakeDataTypeAdapter::instance(), fakeTypes(), nullptr);
    EXPECT_EQ(&combo.adapter(), &FakeDataTypeAdapter::instance());
    EXPECT_EQ(kindItemTexts(combo), (std::vector<std::string>{"Speed", "Chord", "Sweep2", "Span"}));
    ASSERT_EQ(combo.types().size(), 4U);
    EXPECT_EQ(combo.types().front(), &fakeType("Speed"));
    EXPECT_EQ(combo.selectedDataType(), nullptr);
    EXPECT_EQ(combo.width(), DataTypeComboBox::kFixedWidth);
}

TEST_F(DataTypeComboBoxKindTest, ATypeEqualToAnEarlierOneIsLeftOut)
{
    // The adapter's equals() (the names ignoring case): the first of the group's order stays.
    std::vector<const DataType*> types = fakeTypes();
    types.insert(types.begin(), &Gui::Test::fakeSpanInCapitals());
    const DataTypeComboBox combo(FakeDataTypeAdapter::instance(), types, nullptr);
    EXPECT_EQ(kindItemTexts(combo), (std::vector<std::string>{"Speed", "Chord", "Sweep2", "Span"}));
    EXPECT_EQ(combo.types().back(), &fakeType("Span"));
    EXPECT_THROW(
        std::ignore = DataTypeComboBox(FakeDataTypeAdapter::instance(), {nullptr}, nullptr),
        BugError);
}

TEST_F(DataTypeComboBoxKindTest, TheGroupsAreTheAdaptersInTheirOrder)
{
    // A submenu per group of the adapter, titled by it; each group's types by compare() (the
    // priority); a group without types hidden; the selected type's group and item checked.
    const KindWindow window;
    ASSERT_TRUE(window.isActive());
    DataTypeComboBox& combo = window.combo();
    combo.setSelectedType(&fakeType("<html>Sweep<sup>2</sup></html>"));
    const Gui::Test::OffscreenPopupWarnings warnings;
    combo.showPopup();
    EXPECT_EQ(kindGroupLines(combo),
              (std::vector<std::string>{"Lengths: Chord | Span",
                                        "Speeds (checked): Speed | [x] Sweep2", "Unused hidden"}));
    combo.hidePopup();
}

TEST_F(DataTypeComboBoxKindTest, TheSearchMatchesTheTextsAndSortsByTheSortKeys)
{
    // Java: the filter matches getDisplayString(), the list sorts toString() ignoring case: the
    // name with its tags ('<' first), so Sweep2 comes before Span and Speed.
    const KindWindow window;
    ASSERT_TRUE(window.isActive());
    DataTypeComboBox&                       combo = window.combo();
    const Gui::Test::OffscreenPopupWarnings warnings;
    combo.showPopup();
    QTest::keyClicks(&combo.searchField(), QStringLiteral("s"));
    EXPECT_EQ(kindSearchRows(combo), (std::vector<std::string>{"Sweep2", "Span", "Speed"}));
    combo.searchField().clear();
    QTest::keyClicks(&combo.searchField(), QStringLiteral("html"));
    EXPECT_TRUE(kindSearchRows(combo).empty());
    combo.hidePopup();
}

TEST_F(DataTypeComboBoxKindTest, ASelectionShowsTheAdaptersText)
{
    DataTypeComboBox combo(FakeDataTypeAdapter::instance(), fakeTypes(), nullptr);
    const QSignalSpy changes(&combo, &DataTypeComboBox::selectedTypeChanged);
    combo.setSelectedType(&fakeType("<html>Sweep<sup>2</sup></html>"));
    EXPECT_EQ(changes.count(), 1);
    EXPECT_EQ(combo.selectedDataType(), &fakeType("<html>Sweep<sup>2</sup></html>"));
    EXPECT_EQ(combo.currentIndex(), 2);
    EXPECT_EQ(combo.shownText(), QStringLiteral("Sweep2"));
    EXPECT_EQ(combo.toolTip(), QStringLiteral("Sweep2"));
    // A type equal to the selected one (SPAN for Span) changes nothing; one that is no item is
    // shown apart.
    combo.setSelectedType(&fakeType("Span"));
    combo.setSelectedType(&Gui::Test::fakeSpanInCapitals());
    EXPECT_EQ(changes.count(), 2);
    EXPECT_EQ(combo.selectedDataType(), &fakeType("Span"));
}

TEST_F(DataTypeComboBoxKindTest, TheFlightDataTypesConveniencesRefuseAnotherKind)
{
    DataTypeComboBox combo(FakeDataTypeAdapter::instance(), fakeTypes(), nullptr);
    EXPECT_EQ(combo.selectedType(), nullptr);
    combo.setSelectedType(&fakeType("Chord"));
    EXPECT_THROW(std::ignore = combo.selectedType(), BugError);
    EXPECT_THROW(std::ignore = combo.groupMenu(FlightDataTypeGroup::TIME), BugError);
    EXPECT_EQ(combo.groupMenu(Gui::Test::kFakeSpeeds).title(), QStringLiteral("Speeds"));
    EXPECT_THROW(std::ignore = combo.groupMenu(3), BugError);
    // A flight data type is of another kind: the adapter refuses it.
    EXPECT_THROW(combo.setSelectedType(&FlightDataType::builtin(FlightDataTypeId::TYPE_ALTITUDE)),
                 BugError);
}

}  // namespace

}  // namespace QtRocket::Gui

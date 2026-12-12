// The component analysis' data types as the widgets generic over the kind of data type see them
// (CADataTypeAdapter: OpenRocket's GroupableAndSearchableComboBox<CADataTypeGroup, CADataType>
// and CAPlotTypeSelector over CADataTypes): the groups by priority, the names without their HTML
// tags (CAPlotTypeSelector.getDisplayString()) but sorted with it (toString()), CADataType's
// equality, hash codes and order.

#include "QtRocket/gui/widgets/CADataTypeAdapter.h"

#include <tuple>
#include <vector>

#include <QString>

#include <gtest/gtest.h>

#include "FakeDataType.h"
#include "GuiTestSupport.h"
#include "QtRocket/componentanalysis/CADataType.h"
#include "QtRocket/componentanalysis/CADataTypeGroup.h"
#include "QtRocket/componentanalysis/CADomainDataType.h"
#include "QtRocket/gui/util/EnumText.h"
#include "QtRocket/simulation/DataType.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

namespace
{

using CADataTypeAdapterTest = Gui::Test::GuiTest;

[[nodiscard]] const CADataType& caType(CADataTypeId id)
{
    return CADataType::get(id);
}

TEST_F(CADataTypeAdapterTest, TheGroupsAreTheCADataTypeGroupsByPriority)
{
    const CADataTypeAdapter& adapter = CADataTypeAdapter::instance();
    EXPECT_EQ(&adapter, &CADataTypeAdapter::instance());
    // CADataTypeGroup.DOMAIN, STABILITY, DRAG, ROLL (priorities 0, 10, 20, 30).
    EXPECT_EQ(adapter.groupTitles(),
              (std::vector<QString>{QStringLiteral("Domain Parameter"), QStringLiteral("Stability"),
                                    QStringLiteral("Drag Characteristics"),
                                    QStringLiteral("Roll Dynamics")}));
    EXPECT_EQ(CADataTypeAdapter::groupIndex(CADataTypeGroup::DOMAIN_PARAMETER), 0U);
    EXPECT_EQ(CADataTypeAdapter::groupIndex(CADataTypeGroup::ROLL), 3U);
    EXPECT_EQ(adapter.groupOf(caType(CADataTypeId::CP_X)), 1U);
    EXPECT_EQ(adapter.groupOf(caType(CADataTypeId::TOTAL_CD)), 2U);
    EXPECT_EQ(adapter.groupOf(caType(CADataTypeId::TOTAL_ROLL_COEFFICIENT)), 3U);
    EXPECT_EQ(adapter.groupOf(CADomainDataType::get(CADataTypeId::MACH)), 0U);
}

TEST_F(CADataTypeAdapterTest, TheTypesAreShownWithoutTheirHtmlAndSortedWithIt)
{
    const CADataTypeAdapter& adapter = CADataTypeAdapter::instance();
    const CADataType&        totalCD = caType(CADataTypeId::TOTAL_CD);
    const CADataType&        cna     = caType(CADataTypeId::CNA);
    const CADataType&        cp      = caType(CADataTypeId::CP_X);
    // removeHTMLTags() of the names; toString() keeps them.
    EXPECT_EQ(adapter.text(totalCD), QStringLiteral("Total CD"));
    EXPECT_EQ(adapter.sortKey(totalCD), "<html>Total C<sub>D</sub>");
    EXPECT_EQ(caDataTypeText(totalCD), QStringLiteral("<html>Total C<sub>D</sub>"));
    // CNa's name, a literal of CADataType.java (no key), with the Greek alpha.
    EXPECT_EQ(adapter.text(cna), QString::fromUtf8("CN\xCE\xB1"));
    EXPECT_EQ(adapter.text(cp), QStringLiteral("CP"));
    EXPECT_TRUE(adapter.equals(totalCD, totalCD));
    EXPECT_FALSE(adapter.equals(totalCD, cp));
    EXPECT_EQ(adapter.hashCode(totalCD), totalCD.hashCode());
    EXPECT_EQ(adapter.compare(cp, totalCD), cp.compareTo(totalCD));
    EXPECT_LT(adapter.compare(cp, totalCD), 0);
    EXPECT_EQ(adapter.compare(cna, cna), 0);
    const std::vector<const DataType*> erased =
        CADataTypeAdapter::dataTypes(CADataType::allTypes());
    ASSERT_EQ(erased.size(), 10U);
    EXPECT_EQ(erased.front(), &cp);
}

TEST_F(CADataTypeAdapterTest, ATypeOfAnotherKindIsRefused)
{
    const CADataTypeAdapter& adapter = CADataTypeAdapter::instance();
    const DataType&          fake    = Gui::Test::fakeType("Span");
    EXPECT_THROW(std::ignore = adapter.text(fake), BugError);
    EXPECT_THROW(std::ignore = adapter.groupOf(fake), BugError);
    EXPECT_THROW(std::ignore = adapter.equals(caType(CADataTypeId::CP_X), fake), BugError);
}

}  // namespace

}  // namespace QtRocket::Gui

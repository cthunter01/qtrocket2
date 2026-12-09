#include "QtRocket/gui/figure/DesignViewType.h"

#include <optional>

#include <QString>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/figure3d/RenderMode.h"
#include "QtRocket/gui/figure/RocketPanel.h"

namespace QtRocket::Gui
{

namespace
{

using DesignViewTypeTest = Test::GuiTest;

// RocketPanel.VIEW_TYPE: the order of values(), is3d, the 2D views' RocketFigure views, the 3D
// views' RocketFigure3d types (their RenderMode), the names of the constants and the texts.
TEST_F(DesignViewTypeTest, IsOpenRocketsViewType)
{
    EXPECT_EQ(kAllDesignViewTypes[0], DesignViewType::TOP_VIEW);
    EXPECT_EQ(kAllDesignViewTypes[1], DesignViewType::SIDE_VIEW);
    EXPECT_EQ(kAllDesignViewTypes[2], DesignViewType::BACK_VIEW);
    EXPECT_EQ(kAllDesignViewTypes[3], DesignViewType::FIGURE_3D);
    EXPECT_EQ(kAllDesignViewTypes[4], DesignViewType::UNFINISHED);
    EXPECT_EQ(kAllDesignViewTypes[5], DesignViewType::FINISHED);
    EXPECT_EQ(kDefaultDesignViewType, DesignViewType::SIDE_VIEW);

    EXPECT_FALSE(is3DViewType(DesignViewType::TOP_VIEW));
    EXPECT_FALSE(is3DViewType(DesignViewType::SIDE_VIEW));
    EXPECT_FALSE(is3DViewType(DesignViewType::BACK_VIEW));
    EXPECT_TRUE(is3DViewType(DesignViewType::FIGURE_3D));
    EXPECT_TRUE(is3DViewType(DesignViewType::UNFINISHED));
    EXPECT_TRUE(is3DViewType(DesignViewType::FINISHED));

    EXPECT_EQ(figureViewOf(DesignViewType::TOP_VIEW), std::optional(FigureView::TOP));
    EXPECT_EQ(figureViewOf(DesignViewType::SIDE_VIEW), std::optional(FigureView::SIDE));
    EXPECT_EQ(figureViewOf(DesignViewType::BACK_VIEW), std::optional(FigureView::BACK));
    EXPECT_EQ(figureViewOf(DesignViewType::FIGURE_3D), std::nullopt);
    EXPECT_EQ(designViewTypeOf(FigureView::TOP), DesignViewType::TOP_VIEW);
    EXPECT_EQ(designViewTypeOf(FigureView::SIDE), DesignViewType::SIDE_VIEW);
    EXPECT_EQ(designViewTypeOf(FigureView::BACK), DesignViewType::BACK_VIEW);

    // RocketFigure3d.setType(): TYPE_FIGURE is the x-ray mode.
    EXPECT_EQ(renderModeOf(DesignViewType::FIGURE_3D), std::optional(RenderMode::XRAY));
    EXPECT_EQ(renderModeOf(DesignViewType::UNFINISHED), std::optional(RenderMode::UNFINISHED));
    EXPECT_EQ(renderModeOf(DesignViewType::FINISHED), std::optional(RenderMode::FINISHED));
    EXPECT_EQ(renderModeOf(DesignViewType::SIDE_VIEW), std::nullopt);

    EXPECT_EQ(designViewTypeName(DesignViewType::TOP_VIEW), "TopView");
    EXPECT_EQ(designViewTypeName(DesignViewType::SIDE_VIEW), "SideView");
    EXPECT_EQ(designViewTypeName(DesignViewType::BACK_VIEW), "BackView");
    EXPECT_EQ(designViewTypeName(DesignViewType::FIGURE_3D), "Figure3D");
    EXPECT_EQ(designViewTypeName(DesignViewType::UNFINISHED), "Unfinished");
    EXPECT_EQ(designViewTypeName(DesignViewType::FINISHED), "Finished");
    EXPECT_EQ(designViewTypeKey(DesignViewType::BACK_VIEW), "RocketPanel.FigTypeAct.BackView");
    EXPECT_EQ(designViewTypeKey(DesignViewType::FIGURE_3D), "RocketPanel.FigTypeAct.Figure3D");
    EXPECT_EQ(designViewTypeKey(DesignViewType::FINISHED), "RocketPanel.FigTypeAct.Finished");

    // messages.properties' RocketPanel.FigTypeAct.*.
    EXPECT_EQ(RocketPanel::viewTypeText(DesignViewType::TOP_VIEW), QStringLiteral("Top view"));
    EXPECT_EQ(RocketPanel::viewTypeText(DesignViewType::SIDE_VIEW), QStringLiteral("Side view"));
    EXPECT_EQ(RocketPanel::viewTypeText(DesignViewType::BACK_VIEW), QStringLiteral("Back view"));
    EXPECT_EQ(RocketPanel::viewTypeText(DesignViewType::FIGURE_3D), QStringLiteral("3D Figure"));
    EXPECT_EQ(RocketPanel::viewTypeText(DesignViewType::UNFINISHED),
              QStringLiteral("3D Unfinished"));
    EXPECT_EQ(RocketPanel::viewTypeText(DesignViewType::FINISHED), QStringLiteral("3D Finished"));
}

}  // namespace

}  // namespace QtRocket::Gui

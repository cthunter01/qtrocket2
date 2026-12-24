#include "QtRocket/print/PrintStroke.h"

#include <limits>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/util/BugError.h"

namespace
{

using QtRocket::BugError;
using QtRocket::PrintStroke;
using Cap  = PrintStroke::Cap;
using Join = PrintStroke::Join;

// The answers are java.awt.BasicStroke's (JDK 17; the probe print-foundation of
// tools/openrocket-print/probes, its PaperNameAndStrokeProbe, printed its getters and the
// messages of the IllegalArgumentExceptions).

TEST(PrintStroke, TheDefaultIsBasicStrokes)
{
    // new BasicStroke(): width 1.0, CAP_SQUARE (2), JOIN_MITER (0), miter limit 10.0, dash null.
    const PrintStroke stroke;
    EXPECT_EQ(stroke.getLineWidth(), 1.0F);
    EXPECT_EQ(stroke.getEndCap(), Cap::SQUARE);
    EXPECT_EQ(stroke.getLineJoin(), Join::MITER);
    EXPECT_EQ(stroke.getMiterLimit(), 10.0F);
    EXPECT_TRUE(stroke.getDashArray().empty());
    EXPECT_FALSE(stroke.isDashed());
    EXPECT_EQ(stroke.getDashPhase(), 0.0F);
    EXPECT_EQ(stroke, PrintStroke::thin());
    EXPECT_EQ(stroke, PrintStroke(1.0F));
}

TEST(PrintStroke, ConstructorsFillInBasicStrokesDefaults)
{
    EXPECT_EQ(PrintStroke::thick(), PrintStroke(4.0F, Cap::SQUARE, Join::MITER, 10.0F));
    const PrintStroke bevel(1.0F, Cap::SQUARE, Join::BEVEL);
    EXPECT_EQ(bevel.getMiterLimit(), 10.0F);
    EXPECT_EQ(bevel.getLineJoin(), Join::BEVEL);
    EXPECT_FALSE(bevel.isDashed());

    // The fin marking guide's fore-end line: BasicStroke(0.7f, CAP_SQUARE, JOIN_MITER, 10f,
    // {4, 6}, 0).
    const PrintStroke dashed(1.0F * 0.7F, Cap::SQUARE, Join::MITER, 10.0F, {4.0F, 6.0F}, 0.0F);
    EXPECT_EQ(dashed.getLineWidth(), 0.7F);
    EXPECT_TRUE(dashed.isDashed());
    EXPECT_EQ(dashed.getDashArray(), (std::vector<float>{4.0F, 6.0F}));
    EXPECT_NE(dashed, PrintStroke(0.7F));
}

TEST(PrintStroke, BasicStrokesArgumentChecksAreBugs)
{
    // IllegalArgumentException "negative width", "miter limit < 1", "dash lengths all zero"
    // (for an empty array too), "negative dash length", "negative dash phase".
    EXPECT_THROW(static_cast<void>(PrintStroke(-1.0F)), BugError);
    EXPECT_THROW(static_cast<void>(PrintStroke(1.0F, Cap::BUTT, Join::MITER, 0.5F)), BugError);
    EXPECT_THROW(
        static_cast<void>(PrintStroke(1.0F, Cap::BUTT, Join::MITER, 10.0F, {0.0F, 0.0F}, 0.0F)),
        BugError);
    EXPECT_THROW(
        static_cast<void>(PrintStroke(1.0F, Cap::BUTT, Join::MITER, 10.0F, {4.0F, -1.0F}, 0.0F)),
        BugError);
    EXPECT_THROW(static_cast<void>(PrintStroke(1.0F, Cap::BUTT, Join::MITER, 10.0F, {4.0F}, -1.0F)),
                 BugError);
}

TEST(PrintStroke, WhatBasicStrokeAccepts)
{
    // A miter limit below 1 is checked only for miter joins; a zero width and a NaN pass.
    EXPECT_NO_THROW(static_cast<void>(PrintStroke(1.0F, Cap::BUTT, Join::BEVEL, 0.5F)));
    EXPECT_NO_THROW(static_cast<void>(PrintStroke(0.0F)));
    EXPECT_NO_THROW(static_cast<void>(PrintStroke(std::numeric_limits<float>::quiet_NaN())));
    // An empty dash array is a solid line here, Java's null (BasicStroke refuses new float[0]).
    EXPECT_EQ(PrintStroke(1.0F, Cap::SQUARE, Join::MITER, 10.0F, {}, 0.0F), PrintStroke());
}

}  // namespace

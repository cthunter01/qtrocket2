#include <gtest/gtest.h>

#include "QtRocket/util/BugError.h"
#include "file/svg/SvgExporterTestSupport.h"

// What the ports of OpenRocket's SVG exporter tests read from a sheet without std::regex: Java's
// String.split() count of a plain delimiter (the counts are Java 17's, of jshell).

namespace
{

using QtRocket::BugError;
using QtRocket::Test::javaSplitLength;

TEST(SvgExporterTestSupport, SplitLengthDropsTheTrailingEmptyPiecesAsJavaDoes)
{
    EXPECT_EQ(javaSplitLength("abc", "<path"), 1U);
    EXPECT_EQ(javaSplitLength("", "<path"), 1U);
    EXPECT_EQ(javaSplitLength("a<pathb<path", "<path"), 2U);
    EXPECT_EQ(javaSplitLength("<pathx<path<path", "<path"), 2U);
    EXPECT_EQ(javaSplitLength("<path", "<path"), 0U);
}

// An empty delimiter is refused at once: it would be found at the same place for ever, a test
// running until it runs out of memory.
TEST(SvgExporterTestSupport, SplitLengthRefusesAnEmptyDelimiter)
{
    EXPECT_THROW(static_cast<void>(javaSplitLength("abc", "")), BugError);
    EXPECT_THROW(static_cast<void>(javaSplitLength("", "")), BugError);
}

}  // namespace

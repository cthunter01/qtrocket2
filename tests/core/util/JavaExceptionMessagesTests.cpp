#include "QtRocket/util/JavaExceptionMessages.h"

#include <gtest/gtest.h>

// The messages JDK 17 gives, as a probe printed them (java.lang.ArrayIndexOutOfBoundsException:
// "Index 1 out of bounds for length 1"; String.substring(): "begin 0, end -1, length 7", the
// message OpenRocket's RockSim import shows for the texture "garbage|...").

namespace
{

using QtRocket::JavaExceptionMessages;

TEST(JavaExceptionMessages, AnIndexOutOfBoundsIsWordedAsTheJdkWordsIt)
{
    EXPECT_EQ(JavaExceptionMessages::indexOutOfBounds(1, 1), "Index 1 out of bounds for length 1");
    EXPECT_EQ(JavaExceptionMessages::indexOutOfBounds(2, 2), "Index 2 out of bounds for length 2");
    EXPECT_EQ(JavaExceptionMessages::indexOutOfBounds(0, 0), "Index 0 out of bounds for length 0");
    EXPECT_EQ(JavaExceptionMessages::indexOutOfBounds(-1, 3),
              "Index -1 out of bounds for length 3");
}

TEST(JavaExceptionMessages, ASubstringOutOfBoundsIsWordedAsTheJdkWordsIt)
{
    EXPECT_EQ(JavaExceptionMessages::substringOutOfBounds(0, -1, 7), "begin 0, end -1, length 7");
    EXPECT_EQ(JavaExceptionMessages::substringOutOfBounds(2, 1, 2), "begin 2, end 1, length 2");
    EXPECT_EQ(JavaExceptionMessages::substringOutOfBounds(0, -1, 0), "begin 0, end -1, length 0");
}

TEST(JavaExceptionMessages, NumbersBeyondTheIntRangeArePrintedInFull)
{
    // A Java int cannot hold them; the messages print whatever they are given.
    EXPECT_EQ(JavaExceptionMessages::indexOutOfBounds(4294967296, 1),
              "Index 4294967296 out of bounds for length 1");
}

}  // namespace

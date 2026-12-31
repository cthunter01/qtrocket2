#include "QtRocket/gui/util/StartupTimes.h"

#include <chrono>

#include <QString>

#include <gtest/gtest.h>

namespace QtRocket::Gui
{

namespace
{

using std::chrono::milliseconds;

TEST(StartupTimes, NamesTheMeasuredParts)
{
    StartupTimes times;
    EXPECT_EQ(times.text(), QString());
    times.data = milliseconds(150);
    EXPECT_EQ(times.text(), QStringLiteral("data 150 ms"));
    times.application = milliseconds(90);
    times.firstWindow = milliseconds(0);
    EXPECT_EQ(times.text(), QStringLiteral("application 90 ms, data 150 ms, first window 0 ms"));
}

}  // namespace

}  // namespace QtRocket::Gui

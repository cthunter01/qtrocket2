// QT_SCALE_FACTOR while the program makes its QApplication (gui/main.cpp): the UI scale times the
// environment's factor, then the environment's own value again, so that no program QtRocket
// starts inherits the scale (OpenRocket's flatlaf.uiScale is a system property of the Java VM,
// which no child process sees). The tests change the variable of their own process, which Qt read
// when GuiTestMain.cpp made the QApplication (unset there), and put it back as they found it.

#include "QtRocket/gui/app/ScaleFactorEnvironment.h"

#include <optional>
#include <string>

#include <QByteArray>
#include <QtEnvironmentVariables>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using ScaleFactorEnvironmentTest = Gui::Test::GuiTest;

/// QT_SCALE_FACTOR's value now, "<unset>" when the variable is not set.
[[nodiscard]] std::string scaleFactorVariableNow()
{
    if (!qEnvironmentVariableIsSet(ScaleFactorEnvironment::kVariable))
    {
        return "<unset>";
    }
    return qgetenv(ScaleFactorEnvironment::kVariable).toStdString();
}

/// Sets QT_SCALE_FACTOR to @p value, or unsets it for nullopt.
void setScaleFactorVariable(const std::optional<QByteArray>& value)
{
    if (value.has_value())
    {
        static_cast<void>(qputenv(ScaleFactorEnvironment::kVariable, *value));
    }
    else
    {
        static_cast<void>(qunsetenv(ScaleFactorEnvironment::kVariable));
    }
}

/// QT_SCALE_FACTOR as the test found it, put back at its end (also when it fails).
class ScopedScaleFactorVariable final
{
public:
    ScopedScaleFactorVariable()
      : m_value(qEnvironmentVariableIsSet(ScaleFactorEnvironment::kVariable)
                    ? std::optional<QByteArray>(qgetenv(ScaleFactorEnvironment::kVariable))
                    : std::nullopt)
    {
    }
    ~ScopedScaleFactorVariable() { setScaleFactorVariable(m_value); }
    ScopedScaleFactorVariable(const ScopedScaleFactorVariable&)            = delete;
    ScopedScaleFactorVariable& operator=(const ScopedScaleFactorVariable&) = delete;
    ScopedScaleFactorVariable(ScopedScaleFactorVariable&&)                 = delete;
    ScopedScaleFactorVariable& operator=(ScopedScaleFactorVariable&&)      = delete;

private:
    std::optional<QByteArray> m_value;
};

TEST_F(ScaleFactorEnvironmentTest, SetsTheScaleThenUnsetsTheVariableTheEnvironmentHadNot)
{
    const ScopedScaleFactorVariable scoped;
    setScaleFactorVariable(std::nullopt);
    ScaleFactorEnvironment environment(1.5);
    EXPECT_EQ(scaleFactorVariableNow(), "1.5");
    EXPECT_TRUE(environment.isApplied());
    // Once the QApplication exists: the programs QtRocket starts see no factor.
    environment.restore();
    EXPECT_EQ(scaleFactorVariableNow(), "<unset>");
    EXPECT_FALSE(environment.isApplied());
    // A second restore() puts back nothing (not over a later change).
    setScaleFactorVariable(QByteArray("1.25"));
    environment.restore();
    EXPECT_EQ(scaleFactorVariableNow(), "1.25");
}

TEST_F(ScaleFactorEnvironmentTest, MultipliesTheEnvironmentsFactorAndPutsItBack)
{
    // gui.start-scaled: the UI scale 1.5 over the environment's 2.
    const ScopedScaleFactorVariable scoped;
    setScaleFactorVariable(QByteArray("2"));
    ScaleFactorEnvironment environment(1.5);
    EXPECT_EQ(scaleFactorVariableNow(), "3");
    environment.restore();
    EXPECT_EQ(scaleFactorVariableNow(), "2");
}

TEST_F(ScaleFactorEnvironmentTest, TheDestructorPutsTheVariableBack)
{
    // A start that fails before the QApplication exists leaves the environment as it found it.
    const ScopedScaleFactorVariable scoped;
    setScaleFactorVariable(QByteArray("2"));
    {
        const ScaleFactorEnvironment environment(0.5);
        EXPECT_EQ(scaleFactorVariableNow(), "1");
    }
    EXPECT_EQ(scaleFactorVariableNow(), "2");
    setScaleFactorVariable(std::nullopt);
    {
        const ScaleFactorEnvironment environment(2.0);
        EXPECT_EQ(scaleFactorVariableNow(), "2");
    }
    EXPECT_EQ(scaleFactorVariableNow(), "<unset>");
}

TEST_F(ScaleFactorEnvironmentTest, TheScaleOneChangesNothing)
{
    const ScopedScaleFactorVariable scoped;
    setScaleFactorVariable(std::nullopt);
    {
        ScaleFactorEnvironment environment(1.0);
        EXPECT_FALSE(environment.isApplied());
        EXPECT_EQ(scaleFactorVariableNow(), "<unset>");
        environment.restore();
        EXPECT_EQ(scaleFactorVariableNow(), "<unset>");
    }
    setScaleFactorVariable(QByteArray("1.25"));
    {
        ScaleFactorEnvironment environment(1.0);
        EXPECT_FALSE(environment.isApplied());
        environment.restore();
        EXPECT_EQ(scaleFactorVariableNow(), "1.25");
    }
    EXPECT_EQ(scaleFactorVariableNow(), "1.25");
}

}  // namespace

}  // namespace QtRocket::Gui

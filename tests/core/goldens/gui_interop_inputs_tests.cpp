// The inputs of the interop check whose saves the GUI tests write (guiInteropInputs() of
// GuiInteropInputs.h): the names InteropCheck (tools/openrocket-goldens/src/main/java/info/
// qtrocket/goldens/InteropCheck.java: GUI_INPUT, "gui-" and each of GUI_TAB_SCENARIOS, then the
// inputs of GUI_RUNS) gives the GUI's saves, which no manifest lists. The core's writer of the
// interop saves (OrkInteropSaves of ork_interop_saves_tests.cpp) removes the files of these inputs
// as the saves of an earlier run, and InteropCheck fails on an .ork file of no input it knows: the
// two lists have to name the same inputs. CI has no Java and never runs the check, so this test
// holds the C++ side to the Java list as it is written there.

#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "goldens/GuiInteropInputs.h"

namespace QtRocket
{

namespace
{

// InteropCheck's inputs of the GUI's saves, in its order: the from-scratch design, the scenarios of
// the tabs (the Motors & Configuration tab's two, the Flight simulations tab's, the Design tab's of
// Milestone 5, plan section 12.6 E8), then the flights QtRocket's GUI ran.
TEST(GuiInteropInputs, AreTheInputsOfInteropCheckInItsOrder)
{
    const std::vector<std::string> expected{"gui-from-scratch",
                                            "gui-flight-configurations",
                                            "gui-multi-stage",
                                            "gui-simulations",
                                            "gui-design-tab-edits",
                                            "gui-run-example-a-simple-model-rocket",
                                            "gui-run-example-clustered-motors"};
    EXPECT_EQ(QtRocket::Test::guiInteropInputs(), expected);
}

}  // namespace

}  // namespace QtRocket

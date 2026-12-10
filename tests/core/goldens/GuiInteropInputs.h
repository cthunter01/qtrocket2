#pragma once

// The inputs of the interop check (tools/openrocket-goldens/InteropCheck.java, README.md there,
// "Interop check") whose saves the GUI tests write, which no manifest lists: InteropCheck's names
// for them, which the GUI's DISABLED_ writers (tests/gui/exit/*InteropSave*) give their files
// (<input>.<form>.ork) and the core's writer (OrkInteropSaves of ork_interop_saves_tests.cpp)
// removes as the saves of an earlier run before it writes its own; and the table of the 3D
// document preferences the GUI's writer of kGuiDocprefsInput sets (kGuiDocprefs), which
// InteropCheck expects in its save.

#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>
#include <vector>

#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/preferences/DocumentPreferences.h"
#include "QtRocket/util/Color.h"
#include "figure3d/Figure3DMaterialSupport.h"
#include "goldens/GoldenGuiReference.h"

namespace QtRocket::Test
{

/// The input of the GUI's from-scratch design (FromScratchInteropSave of
/// tests/gui/exit/from_scratch_exit_tests.cpp; InteropCheck.GUI_INPUT).
inline constexpr std::string_view kGuiFromScratchInput = "gui-from-scratch";

/// A flight QtRocket's GUI runs for the interop check's mode of flight data QtRocket ran (plan
/// section 11.6 E7; FlightDataInteropSave of tests/gui/exit/flight_data_interop_tests.cpp,
/// InteropCheck.GUI_RUNS): an example opened with File > Open, one of its simulations run with
/// the Run button of the Flight simulations tab on the application's executor, and the design
/// saved with Save as, its simulation data included.
struct GuiFlightRun
{
    /// InteropCheck's name of the save's input: "gui-run-" and the example's input.
    std::string_view input;
    /// The example's input of the goldens' manifest ("example-a-simple-model-rocket"),
    /// findGoldenExample() of GoldenExamples.h.
    std::string_view example;
    /// The index of the simulation that runs, from 0 (Java's getSimulation(index)).
    std::size_t simulation{0};
};

/// What GoogleTest prints for a flight that is the parameter of a test (and ctest's test name):
/// its input.
// NOLINTNEXTLINE(readability-identifier-naming): the name GoogleTest looks for
inline void PrintTo(const GuiFlightRun& run, std::ostream* out)
{
    *out << run.input;
}

/// The flights (plan section 11.6: fresh runs in tests fly only "A simple model rocket" #1,
/// "Clustered motors" #1 or "3D printable" #1): the first simulation of "A simple model rocket"
/// and of "Clustered motors". InteropCheck.GUI_RUNS has the same list.
inline constexpr std::array<GuiFlightRun, 2> kGuiFlightRuns{
    GuiFlightRun{.input      = "gui-run-example-a-simple-model-rocket",
                 .example    = "example-a-simple-model-rocket",
                 .simulation = 0},
    GuiFlightRun{.input      = "gui-run-example-clustered-motors",
                 .example    = "example-clustered-motors",
                 .simulation = 0}};

/// The input of the design whose 3D document preferences QtRocket's GUI set (Milestone 6, plan
/// section 13.6 E6; View3DSettingsInteropSave of tests/gui/exit/view3d_settings_interop_tests.cpp,
/// InteropCheck.GUI_DOCPREFS_INPUT): the example kGuiDocprefsExample opened with File > Open in a
/// design window whose 3D view is live, the eleven preferences of kGuiDocprefs set through View
/// settings, and the design saved with Save as. InteropCheck has OpenRocket load the example as the
/// input and expects the eleven <pref> lines in the save's file as its own saver writes them, and
/// the document preferences it gets from its own save of the example with those of kGuiDocprefs
/// put (all but the level of detail, which OpenRocket's loader drops from any file: it reads no
/// <pref> of type "integer"; QtRocket's DocumentPreferencesHandler reads it, a deviation).
inline constexpr std::string_view kGuiDocprefsInput = "gui-3d-docprefs";

/// The example kGuiDocprefsInput opens (InteropCheck.GUI_DOCPREFS_EXAMPLE), the input of the
/// goldens' manifest findGoldenExample() of GoldenExamples.h finds.
inline constexpr std::string_view kGuiDocprefsExample = "example-a-simple-model-rocket";

/// How OpenRocket reads a 3D document preference of kGuiDocprefs back (InteropCheck's kinds of
/// GuiDocpref, guiDocprefKindName()).
enum class GuiDocprefKind : std::uint8_t
{
    /// A colour, "R,G,B" (DocumentPreferences.getColor(), a string value).
    COLOR,
    /// The level of detail, the name of a RenderQuality constant (getInt(), the constant's ordinal
    /// as an integer value, read as GraphicsQualitySettings.RenderQuality).
    QUALITY,
    /// A flag, "true" or "false" (getBoolean(), a boolean value).
    BOOLEAN,
};

/// InteropCheck's name of @p kind: "color", "quality" or "boolean".
[[nodiscard]] constexpr std::string_view guiDocprefKindName(GuiDocprefKind kind) noexcept
{
    switch (kind)
    {
        case GuiDocprefKind::COLOR:
            return "color";
        case GuiDocprefKind::QUALITY:
            return "quality";
        case GuiDocprefKind::BOOLEAN:
            return "boolean";
    }
    return "";
}

/// A 3D document preference of kGuiDocprefs: its key, how it is read, and its value as the table
/// writes it ("R,G,B" for a colour, the RenderQuality constant's name for the level of detail,
/// "true" or "false" for a flag).
struct GuiDocpref
{
    std::string_view key;
    GuiDocprefKind   kind{GuiDocprefKind::BOOLEAN};
    std::string_view value;
};

/// The eleven 3D document preferences View3DSettingsInteropSave sets through View settings and
/// InteropCheck expects in its save (InteropCheck.GUI_DOCPREFS, the same table: the
/// GuiInteropInputs test holds the two equal), in DocumentPreferences' order of the keys
/// (kPref3DBackgroundColor to kPref3DCaretScaleWithView): the two 3D colours (colour buttons), the
/// level of detail (its combo box) and the eight 3D check boxes. Each one is away from its default
/// (the theme's colours, which a design without colours of its own shows; View3DPreferences'
/// application defaults of a store that holds none), so that View settings stores it
/// (View3DPreferences::saveToDocument() removes a value equal to the application's default).
inline constexpr std::array<GuiDocpref, 11> kGuiDocprefs{
    GuiDocpref{.key   = DocumentPreferences::kPref3DBackgroundColor,
               .kind  = GuiDocprefKind::COLOR,
               .value = "32,48,64"},
    GuiDocpref{.key   = DocumentPreferences::kPref3DTextColor,
               .kind  = GuiDocprefKind::COLOR,
               .value = "240,200,40"},
    GuiDocpref{.key   = DocumentPreferences::kPref3DRenderQuality,
               .kind  = GuiDocprefKind::QUALITY,
               .value = "MEDIUM"},
    GuiDocpref{.key   = DocumentPreferences::kPref3DShadowsEnabled,
               .kind  = GuiDocprefKind::BOOLEAN,
               .value = "true"},
    GuiDocpref{.key   = DocumentPreferences::kPref3DAmbientOcclusionEnabled,
               .kind  = GuiDocprefKind::BOOLEAN,
               .value = "true"},
    GuiDocpref{.key   = DocumentPreferences::kPref3DRoughnessBumpEnabled,
               .kind  = GuiDocprefKind::BOOLEAN,
               .value = "false"},
    GuiDocpref{.key   = DocumentPreferences::kPref3DOriginAxesVisible,
               .kind  = GuiDocprefKind::BOOLEAN,
               .value = "true"},
    GuiDocpref{.key   = DocumentPreferences::kPref3DLightVisualizersVisible,
               .kind  = GuiDocprefKind::BOOLEAN,
               .value = "true"},
    GuiDocpref{.key   = DocumentPreferences::kPref3DCameraPointOfInterestVisible,
               .kind  = GuiDocprefKind::BOOLEAN,
               .value = "true"},
    GuiDocpref{.key   = DocumentPreferences::kPref3DRotateRocketOnDrag,
               .kind  = GuiDocprefKind::BOOLEAN,
               .value = "false"},
    GuiDocpref{.key   = DocumentPreferences::kPref3DCaretScaleWithView,
               .kind  = GuiDocprefKind::BOOLEAN,
               .value = "true"}};

/// The value a document holds for @p docpref once View settings stored it (a
/// DocumentPreferences::Value, as OpenRocket's DocumentPreferences holds it): a colour's "R,G,B" as
/// a string (DocumentPreferences::putColor()), the level of detail's RenderQuality as its ordinal,
/// an int (View3DPreferences::saveToDocument()), a flag as a bool; nullopt for a value of the table
/// that its kind cannot have (a colour that DocumentPreferences::parseColor() and stringifyColor()
/// do not give back as written, the name of no RenderQuality, a flag neither "true" nor "false").
[[nodiscard]] inline std::optional<DocumentPreferences::Value> guiDocprefStoredValue(
    const GuiDocpref& docpref)
{
    switch (docpref.kind)
    {
        case GuiDocprefKind::COLOR:
        {
            const std::optional<Color> color = DocumentPreferences::parseColor(docpref.value);
            if (!color.has_value() || DocumentPreferences::stringifyColor(*color) != docpref.value)
            {
                return std::nullopt;
            }
            return DocumentPreferences::Value(std::string(docpref.value));
        }
        case GuiDocprefKind::QUALITY:
        {
            const std::optional<RenderQuality> quality = renderQualityNamed(docpref.value);
            if (!quality.has_value())
            {
                return std::nullopt;
            }
            return DocumentPreferences::Value(static_cast<int>(*quality));
        }
        case GuiDocprefKind::BOOLEAN:
            if (docpref.value == "true" || docpref.value == "false")
            {
                return DocumentPreferences::Value(docpref.value == "true");
            }
            return std::nullopt;
    }
    return std::nullopt;
}

/// Every input of the GUI's saves, in InteropCheck's order: kGuiFromScratchInput; "gui-<scenario>"
/// of the scenarios of the tabs (kGuiTabScenarios, the Motors & Configuration tab's, then
/// kGuiSimulationsScenario, the Flight simulations tab's, then kGuiDesignTabScenario, the Design
/// tab's, then kGuiDesignView3DScenario, the Design tab's design view in 3D (Milestone 6, plan
/// section 13.6 E7): FlightConfigurationsInteropSave of flight_configurations_exit_tests.cpp,
/// SimulationsInteropSave of simulations_exit_tests.cpp, DesignTabInteropSave of
/// design_tab_exit_tests.cpp and DesignView3DInteropSave of design_view_3d_exit_tests.cpp,
/// InteropCheck.GUI_TAB_SCENARIOS); then the inputs of kGuiFlightRuns; last kGuiDocprefsInput.
[[nodiscard]] inline std::vector<std::string> guiInteropInputs()
{
    std::vector<std::string> inputs{std::string(kGuiFromScratchInput)};
    for (const std::string_view scenario : kGuiTabScenarios)
    {
        inputs.push_back(std::format("gui-{}", scenario));
    }
    inputs.push_back(std::format("gui-{}", kGuiSimulationsScenario));
    inputs.push_back(std::format("gui-{}", kGuiDesignTabScenario));
    inputs.push_back(std::format("gui-{}", kGuiDesignView3DScenario));
    for (const GuiFlightRun& run : kGuiFlightRuns)
    {
        inputs.emplace_back(run.input);
    }
    inputs.emplace_back(kGuiDocprefsInput);
    return inputs;
}

}  // namespace QtRocket::Test

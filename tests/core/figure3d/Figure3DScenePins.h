#pragma once

// The 3D scene's pins: OpenRocket's camera and picks of its 3D design view as QtRocket shows them,
// which the gui-pins family "figure3d-scene" (tools/openrocket-gui-pins/figure3d-scene,
// ScenePinsProbe; README.md, "figure3d-scene", which says what every value is and how it is
// computed) writes into tests/data/goldens/gui/figure3d-scene/. Test-only, Qt-free:
// QtRocket_test_support, so that the core's camera, input and picker (Milestone 6, run 2:
// Figure3DSceneGolden) and the GUI's 3D tests compare with the same tables.
//
// For each design of OpenDesignsExitGolden (an example's re-save has its example's run) and the
// cases of figure3d-scene/cases.txt: the design view's scene in a window of 800 x 400 driven
// through a scripted sequence of steps (a rocket drag, a light drag, the wheel, a pan, the zoom
// selector, zoom to fit, the camera's orbit, F, resizes), the camera after each step, and after
// three of them the component picked at the centre of each of 40 x 20 cells, the rays of three
// cells and a sample of each component picked robustly. The camera reads no mesh; the picks are
// made on the meshes with QtRocket's fixes of OpenRocket's bugs 104-114 (figure3d-meshes): every
// value is QtRocket's, Java's own stands beside each value a fix changes (the key "java", which the
// typed records leave out), and each document's "toolFixes" lists the JSON pointers of those
// values per fix. The reader checks that every pointer has its Java value and every Java value its
// pointer. cases.json also holds "A simple model rocket" in a framebuffer of 1000 x 500 and with
// the drag sensitivities 2.5 and 0.3 (each through every step) and the two scenes of OpenRocket's
// CameraPointOfInterestPassTest (the rotation pivot marker).
//
// Figure3DScenePinChecks.h compares QtRocket's values with a record, with the tolerances of
// decision O-M6-12 and the neighbour rule of the picks.

#include <array>
#include <cstddef>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <nlohmann/json_fwd.hpp>

#include "QtRocket/util/Error.h"
#include "figure3d/Figure3DMeshPins.h"

namespace QtRocket::Test
{

/// The schema version of the family (gen_figure3d_scene_pins.py's SCHEMA_VERSION).
inline constexpr int kFigure3DScenePinsSchemaVersion = 1;

/// The pick grid: kScenePickColumns x kScenePickRows cells of kScenePickCell logical pixels of
/// the 800 x 400 window, picked at their centres (kScenePickCell / 2 + kScenePickCell * index).
inline constexpr std::size_t kScenePickColumns = 40;
inline constexpr std::size_t kScenePickRows    = 20;
inline constexpr int         kScenePickCell    = 20;

/// A pick row's character for a cell where nothing is picked.
inline constexpr char kScenePickNothing = '.';

/// A component the scene's objects select (its own parts, or the motors of a mount), with the
/// code its picks show.
struct SceneComponentPin
{
    /// Its index in tree order (the rocket 0), as figure3d-meshes counts.
    std::size_t tree{};
    std::string className;
    std::string name;
    char        code{};
};

/// The design view's 3D settings a run applied (Figure3DPreferences: the design's, else the
/// preferences' defaults).
struct SceneSettingsPin
{
    /// "LOW", "MEDIUM" or "HIGH".
    std::string quality;
    bool        rotateRocketOnDrag{};
    double      dragSensitivity{};
};

/// The camera and the scene after a step (README.md, "figure3d-scene", "A step"). Every number is
/// a float of OpenRocket's (as a double).
struct SceneCameraPin
{
    std::string step;
    /// The window's width and height, the framebuffer's width and height.
    std::array<int, 4> viewport{};
    /// Yaw and pitch (radians).
    double angleX{};
    double angleY{};
    double distance{};
    double fov{};
    double aspect{};
    /// The effective clipping planes ("near" and "far": Windows defines macros of those names).
    double                nearPlane{};
    double                farPlane{};
    double                minZoom{};
    double                maxZoom{};
    std::array<double, 3> centerOfInterest{};
    std::array<double, 3> viewOffset{};
    /// The effective look-at target (the centre of interest plus the view offset).
    std::array<double, 3> lookAt{};
    std::array<double, 3> position{};
    /// The view and projection matrices, column-major.
    std::array<double, 16> view{};
    std::array<double, 16> projection{};
    double                 zoomScale{};
    double                 focusedDistance{};
    bool                   fitting{};
    bool                   rotateRocketOnDrag{};
    /// The rocket's drag rotation: its yaw and roll (radians) and its transform about the pivot
    /// (column-major).
    double                 rocketYaw{};
    double                 rocketRoll{};
    std::array<double, 16> rocketTransform{};
    std::array<double, 3>  pivot{};
    /// The rotation pivot marker's position (CameraPointOfInterestPass.getMarkerPosition()).
    std::array<double, 3> marker{};
    /// The main light's direction.
    std::array<double, 3> light{};
};

/// The ray of a cell's centre.
struct ScenePickRayPin
{
    std::size_t           row{};
    std::size_t           column{};
    std::array<double, 3> origin{};
    std::array<double, 3> direction{};
};

/// A component picked robustly at a cell's centre (2 pixels around it pick it too, and no other
/// object lies within a relative 1e-3 of its distance along the ray), with the distance of its hit.
struct ScenePickSamplePin
{
    std::size_t tree{};
    std::size_t row{};
    std::size_t column{};
    double      distance{};
};

/// The picks after a step.
struct ScenePickPin
{
    std::string step;
    /// kScenePickRows rows of kScenePickColumns codes (kScenePickNothing where nothing is picked).
    std::vector<std::string>        rows;
    std::vector<ScenePickRayPin>    rays;
    std::vector<ScenePickSamplePin> samples;
};

/// A run of the steps on a design's scene.
struct SceneRunPin
{
    SceneSettingsPin settings;
    /// Rocket::getBoundingBox() (m): min x, y, z, max x, y, z.
    std::array<double, 6>          bounds{};
    std::vector<SceneComponentPin> components;
    /// The viewport the run started in (window width, height, framebuffer width, height).
    std::array<int, 4>          viewport{};
    std::vector<SceneCameraPin> steps;
    std::vector<ScenePickPin>   picks;

    /// The step @p name, or null.
    [[nodiscard]] const SceneCameraPin* step(std::string_view name) const;
    /// The picks after the step @p name, or null.
    [[nodiscard]] const ScenePickPin* pick(std::string_view name) const;
    /// The component of the code @p code, or null (for kScenePickNothing too).
    [[nodiscard]] const SceneComponentPin* componentOfCode(char code) const;
    /// The tree index of the component picked at (@p row, @p column) of @p pick, or nullopt where
    /// nothing is.
    [[nodiscard]] std::optional<std::size_t> pickedAt(const ScenePickPin& pick, std::size_t row,
                                                      std::size_t column) const;
};

/// A design's document.
struct SceneDesignPin
{
    std::string                        design;
    std::string                        kind;
    std::string                        file;
    std::string                        configuration;
    SceneRunPin                        run;
    std::vector<MeshToolFixEntriesPin> toolFixes;
};

/// A scene of CameraPointOfInterestPassTest.
struct SceneMarkerPin
{
    std::array<double, 3>  pivot{};
    std::array<double, 3>  lookAt{};
    std::array<double, 3>  viewOffset{};
    std::array<double, 3>  centerOfInterest{};
    std::array<double, 3>  position{};
    std::array<double, 16> view{};
    /// getMarkerPosition() with "Rotate rocket when dragging" on and off.
    std::array<double, 3> markerRotateRocket{};
    std::array<double, 3> markerOrbitCamera{};
};

/// A case of cases.json.
struct SceneCasePin
{
    std::string name;
    /// "case" (a design of cases.txt), "scaled" (a design in a framebuffer of 1000 x 500, a
    /// display scale of 1.25), "sensitivity" (a design with another drag sensitivity, its run's
    /// settings) or "marker".
    std::string kind;
    /// A case's quality, stages (whether each is active) and component lines (figure3d-meshes'
    /// format: MeshCasePin).
    std::optional<MeshPinQuality>     quality;
    std::vector<bool>                 stagesActive;
    std::vector<MeshCaseComponentPin> components;
    /// The design of a "scaled" or "sensitivity" case.
    std::string design;
    /// The run of a case, or of the design of a "scaled" or "sensitivity" case (every step).
    std::optional<SceneRunPin> run;
    /// A marker scene.
    std::optional<SceneMarkerPin> marker;
};

/// A design as index.json lists it.
struct SceneIndexDesignPin
{
    std::string design;
    std::string kind;
    std::string file;
    /// The document that holds it.
    std::string pins;
    /// The example whose run an example's re-save has (empty for any other design).
    std::string sameAs;
};

/// What every run shares (index.json's "constants").
struct SceneConstantsPin
{
    std::array<int, 2>       window{};
    std::size_t              columns{};
    std::size_t              rows{};
    int                      cell{};
    std::string              codes;
    std::vector<std::string> steps;
    std::vector<std::string> picked;
    /// The cells whose rays are recorded (row, column).
    std::vector<std::array<std::size_t, 2>> rayCells;
    int                                     sampleMargin{};
    double                                  sampleDepthGap{};
    /// The display modes whose picks are the same.
    std::vector<std::string> modes;
};

/// The family.
struct Figure3DScenePins
{
    int                              schemaVersion{};
    std::string                      openrocketCommit;
    std::vector<SceneIndexDesignPin> index;
    /// The fixes that change a value of the family (figure3d-meshes' rules).
    std::vector<MeshToolFixPin> toolFixes;
    SceneConstantsPin           constants;
    /// The documents of the designs, by design name (an example's re-save has none: design()).
    std::map<std::string, SceneDesignPin, std::less<>> documents;
    std::vector<SceneCasePin>                          cases;
    std::vector<MeshToolFixEntriesPin>                 caseToolFixes;

    /// The document of the design @p name (the example's for an example's re-save), or null.
    [[nodiscard]] const SceneDesignPin* design(std::string_view name) const;

    /// The case @p name, or null.
    [[nodiscard]] const SceneCasePin* findCase(std::string_view name) const;
};

/// Interprets a design's parsed document (ErrorCode::PARSE, with the place, when a member is
/// missing or of the wrong type, the schema is another, a pick is not a grid of the run's codes,
/// or a fix's pointer and the Java values do not match).
[[nodiscard]] Result<SceneDesignPin> parseFigure3DSceneDesign(const nlohmann::json& document);

/// Interprets parsed cases.json, its cases and its fixes' pointers.
[[nodiscard]] Result<std::pair<std::vector<SceneCasePin>, std::vector<MeshToolFixEntriesPin>>>
parseFigure3DSceneCases(const nlohmann::json& document);

/// Reads the family from @p directory: index.json, every document it names and cases.json
/// (ErrorCode::PARSE also when a document does not match the index, a run's steps or picks are
/// not the constants', or a fix's files are not those that list it).
[[nodiscard]] Result<Figure3DScenePins> loadFigure3DScenePins(
    const std::filesystem::path& directory);

/// tests/data/goldens/gui/figure3d-scene/, read and interpreted once per test process.
[[nodiscard]] const Result<Figure3DScenePins>& figure3DScenePins();

/// tests/data/goldens/gui/figure3d-scene/ (the directory figure3DScenePins() reads).
[[nodiscard]] std::filesystem::path figure3DScenePinsDirectory();

/// Reads @p directory's index.json and the one document of the design @p design (its example's
/// for an example's re-save), checked as loadFigure3DScenePins() checks them, so that a test of one
/// design (Figure3DSceneGolden: a ctest process per design) reads 25 kB instead of the family:
/// "documents" holds that document alone (design() finds it under either name) and there are no
/// cases. ErrorCode::NOT_FOUND for a design the index does not list, ErrorCode::PARSE as
/// loadFigure3DScenePins() (the index's fixes are not checked against every document's).
[[nodiscard]] Result<Figure3DScenePins> loadFigure3DSceneDesignPins(
    const std::filesystem::path& directory, std::string_view design);

/// Reads @p directory's index.json and cases.json alone, no design's document: the family's
/// index, fixes, constants and cases, each run checked against the constants (a "scaled" or
/// "sensitivity" case's design must be one the index lists).
[[nodiscard]] Result<Figure3DScenePins> loadFigure3DSceneCasePins(
    const std::filesystem::path& directory);

}  // namespace QtRocket::Test

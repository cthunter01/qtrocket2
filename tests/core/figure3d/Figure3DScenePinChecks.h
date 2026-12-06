#pragma once

// Comparisons of QtRocket's 3D camera, picks and rotation pivot marker with the pins of the
// gui-pins family "figure3d-scene" (Figure3DScenePins.h; README.md, "figure3d-scene"), with the
// tolerances of decision O-M6-12: a camera's float v within 1e-5 max(1, |v|) (world units reach
// thousands, where one float's step exceeds 1e-5), a pick exactly or as a neighbouring cell's
// Java value, a sample's component exactly and its distance within 1e-4 max(1, |d|). Each returns
// the differences as text, empty when everything matches (as CaliperSnapPinChecks does).

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "figure3d/Figure3DScenePins.h"

namespace QtRocket::Test
{

/// The relative tolerance of a camera's value (and of a ray's, a marker's): |a - b| <=
/// kSceneValueTolerance max(1, |pin|).
inline constexpr double kSceneValueTolerance = 1e-5;

/// The relative tolerance of a sample's distance along its ray: |a - b| <=
/// kScenePickDistanceTolerance max(1, |pin|).
inline constexpr double kScenePickDistanceTolerance = 1e-4;

/// QtRocket's camera and scene after a step, as its float values.
struct SceneCameraValues
{
    std::array<int, 4>    viewport{};
    float                 angleX{};
    float                 angleY{};
    float                 distance{};
    float                 fov{};
    float                 aspect{};
    float                 nearPlane{};
    float                 farPlane{};
    float                 minZoom{};
    float                 maxZoom{};
    std::array<float, 3>  centerOfInterest{};
    std::array<float, 3>  viewOffset{};
    std::array<float, 3>  lookAt{};
    std::array<float, 3>  position{};
    std::array<float, 16> view{};
    std::array<float, 16> projection{};
    float                 zoomScale{};
    float                 focusedDistance{};
    bool                  fitting{};
    bool                  rotateRocketOnDrag{};
    float                 rocketYaw{};
    float                 rocketRoll{};
    std::array<float, 16> rocketTransform{};
    std::array<float, 3>  pivot{};
    std::array<float, 3>  marker{};
    std::array<float, 3>  light{};
};

/// QtRocket's picks of a grid: kScenePickRows x kScenePickColumns cells in row-major order, each
/// the tree index of the picked component, or nullopt.
struct ScenePickValues
{
    std::vector<std::optional<std::size_t>> cells;

    /// The cell (@p row, @p column).
    [[nodiscard]] std::optional<std::size_t> at(std::size_t row, std::size_t column) const;
};

/// QtRocket's marker positions of a scene of CameraPointOfInterestPassTest.
struct SceneMarkerValues
{
    std::array<float, 3> pivot{};
    std::array<float, 3> lookAt{};
    std::array<float, 3> markerRotateRocket{};
    std::array<float, 3> markerOrbitCamera{};
};

/// The differences of QtRocket's @p actual camera after a step from @p expected; @p what names it
/// in the texts.
[[nodiscard]] std::vector<std::string> sceneCameraDifferences(const SceneCameraPin&    expected,
                                                              const SceneCameraValues& actual,
                                                              std::string_view         what);

/// The differences of QtRocket's @p actual picks from @p expected of @p run: a cell may hold the
/// pinned component of the cell or of one of its eight neighbours (an edge between two components,
/// or a component and nothing, may move by up to a cell), or nothing where one of them is
/// nothing; and conversely, the pinned value of every cell (a component or nothing) must be
/// QtRocket's value of the cell or of one of its eight neighbours (no pinned component vanishes
/// between its neighbours' values).
[[nodiscard]] std::vector<std::string> scenePickDifferences(const SceneRunPin&     run,
                                                            const ScenePickPin&    expected,
                                                            const ScenePickValues& actual,
                                                            std::string_view       what);

/// The differences of QtRocket's ray (@p origin, @p direction) of a cell's centre from @p expected.
[[nodiscard]] std::vector<std::string> scenePickRayDifferences(
    const ScenePickRayPin& expected, const std::array<float, 3>& origin,
    const std::array<float, 3>& direction, std::string_view what);

/// The differences of QtRocket's pick at a sample's cell centre from @p expected: the component
/// exactly (a sample lies 2 pixels from any edge), its hit's distance along the ray within the
/// tolerance.
[[nodiscard]] std::vector<std::string> scenePickSampleDifferences(
    const ScenePickSamplePin& expected, std::optional<std::size_t> pickedTree, float distance,
    std::string_view what);

/// The differences of QtRocket's marker positions from @p expected.
[[nodiscard]] std::vector<std::string> sceneMarkerDifferences(const SceneMarkerPin&    expected,
                                                              const SceneMarkerValues& actual,
                                                              std::string_view         what);

/// The pinned values of @p pin, as QtRocket's would be (the floats the pins hold).
[[nodiscard]] SceneCameraValues sceneCameraValuesOf(const SceneCameraPin& pin);

/// The pinned picks of @p pick of @p run, as QtRocket's would be.
[[nodiscard]] ScenePickValues scenePickValuesOf(const SceneRunPin& run, const ScenePickPin& pick);

}  // namespace QtRocket::Test

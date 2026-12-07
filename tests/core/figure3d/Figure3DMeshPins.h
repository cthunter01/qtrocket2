#pragma once

// The 3D meshes' pins: OpenRocket's meshes of its 3D view as QtRocket draws them, which the
// gui-pins family "figure3d-meshes" (tools/openrocket-gui-pins/figure3d-meshes, MeshPinsProbe;
// README.md, "figure3d-meshes", which says what every value is and how it is computed) writes into
// tests/data/goldens/gui/figure3d-meshes/. Test-only, Qt-free: QtRocket_test_support, so that the
// core's generators (Milestone 6, run 2: Figure3DMeshGolden) and the GUI's 3D tests compare with
// the same tables.
//
// OpenRocket's RocketMeshBuilder.buildSnapshot() of each design of OpenDesignsExitGolden (the
// sixteen examples at LOW, MEDIUM and HIGH, every other design at HIGH; an example's re-save has
// its example's snapshot) and of the small cases of figure3d-meshes/cases.txt (designs of one
// component of interest, and five primitives, dumped vertex by vertex), with QtRocket's fixes of
// OpenRocket's bugs 104-114 and its decision O-M6-13: every value is QtRocket's, Java's own
// stands beside each value a fix changes (the key "java", which the typed records leave out), and
// each document's "toolFixes" lists the JSON pointers of those values per fix. The reader checks
// that every pointer has its Java value and every Java value its pointer.
//
// A digest (MeshDigestPin) is what Figure3DMeshPinChecks.h's computeMeshDigest() computes of a
// mesh; MeshPinChecks compare with the tolerances of decision O-M6-12.

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <nlohmann/json_fwd.hpp>

#include "QtRocket/util/Error.h"

namespace QtRocket::Test
{

/// The schema version of the family (gen_figure3d_mesh_pins.py's SCHEMA_VERSION).
inline constexpr int kFigure3DMeshPinsSchemaVersion = 1;

/// The render qualities (OpenRocket's GraphicsQualitySettings.RenderQuality).
enum class MeshPinQuality
{
    LOW,
    MEDIUM,
    HIGH,
};

/// "LOW", "MEDIUM" or "HIGH".
[[nodiscard]] std::string_view meshPinQualityName(MeshPinQuality quality) noexcept;

/// The names of the surface ids 0 to 5 (RenderingConstants.SURFACE_ID_*).
inline constexpr std::array<std::string_view, 6> kMeshSurfaceNames{"OUTSIDE", "INSIDE", "FORE",
                                                                   "AFT",     "RIGHT",  "EDGE"};

/// A vertex: its floats (as doubles: every value is a float's exactly; a NaN where the mesh holds
/// one) and its surface id.
struct MeshVertexPin
{
    std::array<double, 3> position{};
    std::array<double, 3> normal{};
    std::array<double, 2> uv{};
    int                   surface{};
};

/// A sampled vertex: its index and its values.
struct MeshSamplePin
{
    std::size_t   index{};
    MeshVertexPin vertex;
};

/// The statistics of one surface id of a mesh: over its vertices, and over its triangles but a fin
/// set's face triangles.
struct MeshSurfacePin
{
    std::size_t           vertices{};
    std::size_t           triangles{};
    std::array<double, 3> sumPosition{};
    std::array<double, 3> sumNormal{};
    std::array<double, 2> sumUv{};
    /// The sum of the triangles' areas (m^2), and of their oriented areas (the halved cross
    /// products).
    double                area{};
    std::array<double, 3> orientedArea{};
    /// Triangles whose doubled area is below 1e-14 m^2, and the others whose winding faces against
    /// the sum of their normals.
    std::size_t degenerate{};
    std::size_t flipped{};
    /// The triangles whose classification (degenerate, flipped) a move of their coordinates by
    /// one ulp could change (README.md, "figure3d-meshes", "Margins"): the degenerate and flipped
    /// counts of a mesh whose floats differ from Java's in their last bits may differ by as many.
    std::size_t fragile{};
};

/// The digest of a mesh (README.md, "figure3d-meshes", "A snapshot").
struct MeshDigestPin
{
    std::size_t vertices{};
    /// Every triangle but a fin set's face triangles (FinFacePin has those).
    std::size_t triangles{};
    /// min x, y, z, max x, y, z over every vertex (0 for an empty mesh).
    std::array<double, 6> bounds{};
    /// FNV-1a 64 over the index list but a fin set's face triangles.
    std::uint64_t indexHash{};
    /// By surface id (0 to 5), those with a vertex or a triangle.
    std::map<int, MeshSurfacePin> surfaces;
    /// The vertices floor(i (n - 1) / 7), i = 0..7 (every vertex of a mesh of at most eight).
    std::vector<MeshSamplePin> samples;
};

/// A part of a component's mesh (RocketMeshBuilder.partitionComponentMesh()).
struct MeshPartPin
{
    /// "PRIMARY" or "SECONDARY".
    std::string   role;
    MeshDigestPin digest;
};

/// An instance: its model matrix (column-major) and the world bounds of its mesh.
struct MeshInstancePin
{
    std::array<double, 16> model{};
    std::array<double, 6>  worldAabb{};
};

/// A fin set's faces, by what any triangulation of the outline shares.
struct FinFacePin
{
    /// The outline's points: the front face's vertices 0 .. points - 1.
    std::size_t points{};
    /// The outline's points welded as FinSetGenerator welds them for JTS (the distinct keys
    /// (Math.round(x / 1e-6), Math.round(y / 1e-6)) of its doubles): the front triangles that are
    /// not degenerate number welded - 2 in any triangulation, none for an outline without area.
    /// Not computed by computeFinFace() (0 there).
    std::size_t welded{};
    /// The front face's triangles (the back face has as many, mirrored), JTS's degenerate ones
    /// too: JTS keeps a point the outline repeats as a triangle of no area, which QtRocket's ear
    /// clipper of the welded outline does not make (finFaceDifferences() compares the triangles
    /// that are not degenerate).
    std::size_t triangles{};
    /// The sum of the front triangles' signed areas (m^2).
    double      area{};
    std::size_t clockwise{};
    std::size_t degenerate{};
    /// The closed outline's length through the front face's vertices (m).
    double perimeter{};
};

/// A motor drawn in a mount.
struct MeshMotorPin
{
    std::string manufacturer;
    std::string designation;
    /// The ThrustCurveMotor's digest.
    std::string                  digest;
    double                       length{};
    double                       diameter{};
    MeshDigestPin                mesh;
    std::vector<MeshInstancePin> instances;
};

/// A component the snapshot draws.
struct MeshComponentPin
{
    /// Its index in tree order (the rocket 0).
    std::size_t                  tree{};
    std::string                  className;
    std::string                  name;
    std::vector<MeshPartPin>     parts;
    std::vector<MeshInstancePin> instances;
    std::optional<FinFacePin>    face;
    std::optional<MeshMotorPin>  motor;
};

/// What the snapshot draws in all.
struct MeshTotalsPin
{
    std::size_t objects{};
    std::size_t drawnVertices{};
    std::size_t drawnTriangles{};
};

/// A design's snapshot at a quality.
struct MeshSnapshotPin
{
    /// The selected flight configuration's id.
    std::string                   configuration;
    std::vector<MeshComponentPin> components;
    MeshTotalsPin                 totals;

    /// The component of tree index @p tree, or null.
    [[nodiscard]] const MeshComponentPin* find(std::size_t tree) const;
};

/// A fix's values in a document: its bug (0 for a decision) or decision, and the JSON pointers of
/// the values it changes.
struct MeshToolFixEntriesPin
{
    int                      bug{};
    std::string              decision;
    std::vector<std::string> entries;
};

/// A design's document.
struct MeshDesignPin
{
    std::string                               design;
    std::string                               kind;
    std::string                               file;
    std::map<MeshPinQuality, MeshSnapshotPin> qualities;
    std::vector<MeshToolFixEntriesPin>        toolFixes;

    /// Its snapshot at @p quality, or null.
    [[nodiscard]] const MeshSnapshotPin* at(MeshPinQuality quality) const;
};

/// A component line of a case's inputs (cases.txt).
struct MeshCaseComponentPin
{
    /// The stage it is added to (0 the case's first; MeshCasePin::stages).
    std::size_t stage{};
    /// 1 for a child of the stage.
    std::size_t depth{};
    std::string className;
    /// The setters' names and value texts, in order.
    std::vector<std::pair<std::string, std::string>> properties;
    bool                                             recorded{};
    bool                                             dumped{};
};

/// A mesh dumped vertex by vertex.
struct MeshDumpPin
{
    /// Its component's tree index (0 for a primitive).
    std::size_t tree{};
    /// "PRIMARY", "SECONDARY", "MOTOR" or "PRIMITIVE".
    std::string                role;
    std::vector<MeshVertexPin> vertices;
    std::vector<std::uint32_t> indices;
};

/// A case of cases.json.
struct MeshCasePin
{
    std::string name;
    /// "case" (a design) or "primitive" (a generator's mesh).
    std::string                   kind;
    std::optional<MeshPinQuality> quality;
    /// A case's stages, in the rocket's order (the first is the case's own): whether each is active
    /// in the case's configuration (an inactive one is made so by _setStageActive(number, false)
    /// after the components are added; cases.txt).
    std::vector<bool> stagesActive;
    /// A case's component lines.
    std::vector<MeshCaseComponentPin> components;
    /// A primitive's generator ("CGCaretGenerator.create", ...) and float arguments.
    std::string         generator;
    std::vector<double> arguments;
    /// A case's recorded components that the snapshot draws, in tree order (a hidden one, or one of
    /// an inactive stage, is absent).
    std::vector<MeshComponentPin> recorded;
    /// What a case's snapshot draws, every component (recorded or not); nullopt for a primitive.
    std::optional<MeshTotalsPin> totals;
    /// A case's dumps (each dumped component's parts, then its motor's), or a primitive's one.
    std::vector<MeshDumpPin> dumps;
    /// A primitive's digest.
    std::optional<MeshDigestPin> mesh;
    /// Java's failure where building the case fails in OpenRocket (bug 105).
    std::optional<std::string> javaError;
};

/// A fix as index.json describes it.
struct MeshToolFixPin
{
    int                      bug{};
    std::string              decision;
    std::string              source;
    std::string              java;
    std::string              qtrocket;
    std::string              rule;
    std::vector<std::string> files;
};

/// A design as index.json lists it.
struct MeshIndexDesignPin
{
    std::string                 design;
    std::string                 kind;
    std::string                 file;
    std::vector<MeshPinQuality> qualities;
    /// The document that holds it.
    std::string pins;
    /// The example whose snapshot an example's re-save has (empty for any other design).
    std::string sameAs;
};

/// The family.
struct Figure3DMeshPins
{
    int                             schemaVersion{};
    std::string                     openrocketCommit;
    std::vector<MeshIndexDesignPin> index;
    std::vector<MeshToolFixPin>     toolFixes;
    /// index.json's "margins", as numbers.
    std::map<std::string, double, std::less<>> margins;
    /// The documents of the designs, by design name (an example's re-save has none: design()).
    std::map<std::string, MeshDesignPin, std::less<>> documents;
    std::vector<MeshCasePin>                          cases;
    std::vector<MeshToolFixEntriesPin>                caseToolFixes;

    /// The document of the design @p name (the example's for an example's re-save), or null.
    [[nodiscard]] const MeshDesignPin* design(std::string_view name) const;

    /// The case @p name, or null.
    [[nodiscard]] const MeshCasePin* findCase(std::string_view name) const;
};

/// Interprets a design's parsed document (ErrorCode::PARSE, with the place, when a member is
/// missing or of the wrong type, the schema is another, or a fix's pointer and the Java values
/// do not match).
[[nodiscard]] Result<MeshDesignPin> parseFigure3DMeshDesign(const nlohmann::json& document);

/// Interprets parsed cases.json, its cases and its fixes' pointers.
[[nodiscard]] Result<std::pair<std::vector<MeshCasePin>, std::vector<MeshToolFixEntriesPin>>>
parseFigure3DMeshCases(const nlohmann::json& document);

/// Reads the family from @p directory: index.json, every document it names and cases.json
/// (ErrorCode::PARSE also when a document does not match the index).
[[nodiscard]] Result<Figure3DMeshPins> loadFigure3DMeshPins(const std::filesystem::path& directory);

/// The JSON pointers the "java" values of @p document stand for (README.md, "Java's values beside
/// QtRocket's"), sorted.
[[nodiscard]] std::vector<std::string> javaValuePointers(const nlohmann::json& document);

/// @p document with Java's values in place of QtRocket's (README.md, "Java's values beside
/// QtRocket's"): every object's "java" applied and removed (a key whose Java value is null
/// removed; a list's elements, or a row's values that are not null, replaced), so that a family's
/// parser reads OpenRocket's own values, which the checks must refuse where a fix changes them. A
/// "toolFixes" member is emptied (its entries are QtRocket's). ErrorCode::PARSE for a Java element
/// of no element.
[[nodiscard]] Result<nlohmann::json> withJavaValues(const nlohmann::json& document);

/// tests/data/goldens/gui/figure3d-meshes/, read and interpreted once per test process.
[[nodiscard]] const Result<Figure3DMeshPins>& figure3DMeshPins();

/// tests/data/goldens/gui/figure3d-meshes/, the family's directory.
[[nodiscard]] std::filesystem::path figure3DMeshPinsDirectory();

/// Reads @p directory's index.json and the document of the design @p design alone (an example's
/// re-save: its example's document), neither cases.json nor any other design's document (the
/// family is 4.2 MB: a test of one design parses its own file): the Figure3DMeshPins of that
/// design, whose index, toolFixes and margins are the family's, whose documents hold that one
/// document (design() finds it by the design's name and by its example's) and whose cases are
/// empty. The document is checked against the index as loadFigure3DMeshPins() checks it; the
/// fixes' "files" are not (that takes every document). ErrorCode::NOT_FOUND for a design the
/// index does not list, ErrorCode::PARSE as loadFigure3DMeshPins().
[[nodiscard]] Result<Figure3DMeshPins> loadFigure3DMeshDesignPins(
    const std::filesystem::path& directory, std::string_view design);

/// Reads @p directory's index.json and cases.json alone, no design's document: the family's
/// index, fixes, margins and cases.
[[nodiscard]] Result<Figure3DMeshPins> loadFigure3DMeshCasePins(
    const std::filesystem::path& directory);

/// @p document with Java's values in place of QtRocket's for the values of the fix @p fix alone
/// ("104" ... "114", or "O-M6-13": its entries in the document's "toolFixes"), every other "java"
/// dropped and "toolFixes" emptied: QtRocket's values with that one fix taken back (a value
/// several fixes change gets Java's value, that of every fix off), which a test of the fix's
/// generator must refuse; withJavaValues() takes back every fix at once. ErrorCode::NOT_FOUND when
/// the document's "toolFixes" lists no entry of @p fix, ErrorCode::PARSE as withJavaValues().
[[nodiscard]] Result<nlohmann::json> withJavaValuesOf(const nlohmann::json& document,
                                                      std::string_view      fix);

/// The designs of OpenDesignsExitGolden, which every figure3d pin family pins (figure3d-meshes,
/// figure3d-materials): their names and kinds in open-designs/designs.py's order, from the goldens'
/// manifest (the examples, their re-saves, the test rockets, the legacy and coverage re-saves, the
/// GUI's design; designs.py's name of an input is its name with '_' for '-').
[[nodiscard]] Result<std::vector<std::pair<std::string, std::string>>> figure3DPinDesigns();

}  // namespace QtRocket::Test

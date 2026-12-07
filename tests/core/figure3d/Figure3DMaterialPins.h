#pragma once

// The 3D materials' pins: what OpenRocket's material binder binds for each object of its 3D view
// in each display mode, as QtRocket binds it, which the gui-pins family "figure3d-materials"
// (tools/openrocket-gui-pins/figure3d-materials, MaterialPinsProbe; README.md,
// "figure3d-materials", which says what every value is and how it is computed) writes into
// tests/data/goldens/gui/figure3d-materials/. Test-only, Qt-free: QtRocket_test_support, so that
// the core's material model (Milestone 6, run 2: Figure3DMaterialGolden and the FramePlan) and the
// GUI's 3D tests compare with the same tables.
//
// For each design of OpenDesignsExitGolden (an example's re-save whose values are the example's
// has none of its own) and each case of figure3d-materials/cases.txt (a design changed by a few
// steps, its scene recorded between them): the scene's objects of RocketMeshBuilder.buildSnapshot()
// (a component's PRIMARY part, its SECONDARY part where its inside appearance is separate, a
// mount's MOTOR), each with its material (AppearanceFactory's Appearance3D: Material3DPin) and, per
// mode, what DefaultMaterialBinder binds and GeometryPass draws (MaterialBindPin), with QtRocket's
// fixes of OpenRocket's bugs 115-117: every value is QtRocket's, Java's own stands beside each
// value a fix changes (the key "java", which the typed records leave out; javaValuePointers() of
// Figure3DMeshPins.h finds them), and each document's "toolFixes" lists the JSON pointers of those
// values per fix. The reader checks that every pointer has its Java value and every Java value its
// pointer. index.json also holds the class defaults, the motors' defaults and the constants.
//
// Figure3DMaterialPinChecks.h compares a record with the values QtRocket's model computes, with the
// tolerances of decision O-M6-12.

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

namespace QtRocket::Test
{

/// The schema version of the family (gen_figure3d_material_pins.py's SCHEMA_VERSION).
inline constexpr int kFigure3DMaterialPinsSchemaVersion = 1;

/// The display modes of the design view's 3D (OpenRocket's DisplaySettings.RenderMode): "3D
/// Finished", "3D Unfinished", "3D Figure".
enum class MaterialPinMode
{
    FINISHED,
    UNFINISHED,
    XRAY,
};

/// "FINISHED", "UNFINISHED" or "XRAY".
[[nodiscard]] std::string_view materialPinModeName(MaterialPinMode mode) noexcept;

/// Where a texture's image comes from: the document's decal images (DecalRegistry; also an image
/// named "/datafiles/textures/..." that an archive brought) or the program's built-in textures
/// (OpenRocket's ResourceDecalImage: rocket/DefaultAppearance.h's resource names).
enum class TextureSourcePin
{
    DOCUMENT,
    BUILTIN,
};

/// A material's texture (an Appearance3D whose decal image loaded).
struct MaterialTexturePin
{
    TextureSourcePin source{};
    /// The image's name: "decals/BodyStripe.png", "/datafiles/textures/balsa.jpg".
    std::string name;
    /// The decal's edge mode: "REPEAT", "MIRROR", "CLAMP" or "STICKER".
    std::string edgeMode;
    /// TextureTransform's scaleFromTop (false for a fin set).
    bool scaleFromTop{};
    /// TextureTransform.getTransformMatrix(), column-major (JOML's get(float[])).
    std::array<double, 16> transform{};
};

/// A material: AppearanceFactory's Appearance3D of an object (its colour in linear light).
struct Material3DPin
{
    std::array<double, 3> color{};
    double                opacity{};
    double                shine{};
    /// The finish's roughness, 0 to 1.
    double roughness{};
    bool   opacityAffectsTexture{};
    /// The style TEXTURED (else SOLID): a texture loaded.
    bool                              textured{};
    std::optional<MaterialTexturePin> texture;
    /// The image of a decal whose bytes could not be read (no texture: the material is SOLID).
    std::optional<std::string> missingImage;
};

/// The texture the binder binds on unit 0.
struct BoundTexturePin
{
    TextureSourcePin source{};
    std::string      name;
    /// The wrap of S and T: "REPEAT", "MIRRORED_REPEAT", "CLAMP_TO_EDGE" or "CLAMP_TO_BORDER".
    std::string wrap;
    /// The border colour of CLAMP_TO_BORDER (QtRocket's fix of bug 115: transparent).
    std::optional<std::array<double, 4>> border;
    /// The bound texture transform, column-major.
    std::array<double, 16> transform{};
};

/// A draw of GeometryPass: its pass ("OPAQUE", "OPAQUE_TEXELS" or "TRANSPARENT"), whether back
/// faces are culled, and the final hideInnerSurfaces uniform.
struct MaterialDrawPin
{
    std::string pass;
    bool        cull{};
    bool        hideInnerSurfaces{};
};

/// What DefaultMaterialBinder binds for an object in a mode, and GeometryPass's draws of it.
struct MaterialBindPin
{
    /// objectColor and materialSpecular (linear light).
    std::array<double, 3> color{};
    std::array<double, 3> specular{};
    /// renderStyle TEXTURED (else SOLID).
    bool   textured{};
    double shine{};
    double roughnessScale{};
    double roughnessStrength{};
    /// textureOpacityAffectsAlpha.
    bool opacityAffectsTexture{};
    /// The effective opacity (TransparencyPolicy.getEffectiveOpacity()).
    double opacity{};
    /// xrayMode.
    bool xray{};
    /// The bound texture (hasTexture), or none.
    std::optional<BoundTexturePin> texture;
    std::vector<MaterialDrawPin>   draws;
};

/// A motor's identity (its object's role is MOTOR).
struct MaterialMotorPin
{
    std::string manufacturer;
    std::string designation;
    /// The ThrustCurveMotor's digest.
    std::string digest;
};

/// An object of the scene: a component's part or a mount's motor, with the number of its
/// instances (one material for all).
struct MaterialObjectPin
{
    /// The component's index in tree order (the rocket 0; a motor's is its mount's).
    std::size_t tree{};
    std::string className;
    std::string name;
    /// "PRIMARY", "SECONDARY" or "MOTOR".
    std::string                                role;
    std::size_t                                instances{};
    std::optional<MaterialMotorPin>            motor;
    Material3DPin                              material;
    std::map<MaterialPinMode, MaterialBindPin> modes;

    /// Its binding in @p mode, or null.
    [[nodiscard]] const MaterialBindPin* at(MaterialPinMode mode) const;
};

/// A fix's values in a document: its bug and the JSON pointers of the values it changes.
struct MaterialToolFixEntriesPin
{
    int                      bug{};
    std::vector<std::string> entries;
};

/// A design's document.
struct MaterialDesignPin
{
    std::string design;
    std::string kind;
    std::string file;
    /// The selected flight configuration's id.
    std::string                            configuration;
    std::vector<MaterialObjectPin>         objects;
    std::vector<MaterialToolFixEntriesPin> toolFixes;

    /// The object of the component @p tree in @p role, or null.
    [[nodiscard]] const MaterialObjectPin* find(std::size_t tree, std::string_view role) const;
};

/// A step of a case (cases.txt).
struct MaterialCaseStepPin
{
    /// "record", "setColor", "setDefaultColor", "setPaint", "setOpacityAffectsTexture",
    /// "setDecalEdgeMode", "setSeparateInside", "setInsidePaint" or "setVisible"
    /// (figure3d-materials/cases.txt says what each does).
    std::string op;
    /// The component (all but record and setDefaultColor).
    std::size_t tree{};
    /// setDefaultColor's class (Java's simple name).
    std::string className;
    /// The colour, r, g, b, a of 0 to 255 (setColor: nullopt clears it; setInsidePaint: nullopt
    /// leaves the component no inside appearance of its own, else new Appearance(paint, 0.0)).
    std::optional<std::array<int, 4>> color;
    /// The flag of setOpacityAffectsTexture, setSeparateInside and setVisible.
    bool value{};
    /// setDecalEdgeMode's mode.
    std::string edgeMode;
    /// record's label, quality ("LOW", "MEDIUM" or "HIGH") and modes.
    std::string                  label;
    std::string                  quality;
    std::vector<MaterialPinMode> modes;
};

/// A case's record: the scene's objects, bound in its step's modes.
struct MaterialCaseRecordPin
{
    std::string                    label;
    std::vector<MaterialObjectPin> objects;
};

/// A case of cases.json.
struct MaterialCasePin
{
    std::string name;
    /// The design (designs.py's name) the steps start from.
    std::string                        design;
    std::string                        about;
    std::vector<MaterialCaseStepPin>   steps;
    std::vector<MaterialCaseRecordPin> records;

    /// The record @p label, or null.
    [[nodiscard]] const MaterialCaseRecordPin* record(std::string_view label) const;
};

/// A component class's defaults at the default preferences.
struct MaterialClassDefaultPin
{
    /// Java's simple name.
    std::string className;
    /// AppearanceFactory.createDefaultFrom(): the class's material of "3D Unfinished".
    Material3DPin unfinished;
    /// The material of a new component of the class (no appearance of its own, its default
    /// finish) in "3D Finished".
    Material3DPin finished;
    /// The class's default colour (the light theme's), r, g, b, a, and in linear light.
    std::array<int, 4>    figureColor{};
    std::array<double, 3> figureLinear{};
    /// TransparencyPolicy.isFigureTransparentComponent() and isTransparentBodyComponent().
    bool figureTransparent{};
    bool bodyShell{};
};

/// A motor's material by its manufacturer (DefaultAppearance.getDefaultAppearance(Motor), shine 0).
struct MaterialMotorDefaultPin
{
    /// The manufacturer's simple name.
    std::string   manufacturer;
    Material3DPin material;
};

/// What every binding shares (the probe checks each against these).
struct MaterialConstantsPin
{
    /// The designs' render quality.
    std::string quality;
    bool        backfaceCulling{};
    bool        renderInternalSurfaces{};
    double      xrayOpacity{};
    double      unfinishedBodyTubeOpacity{};
    std::string minFilter;
    std::string magFilter;
};

/// A fix as index.json describes it.
struct MaterialToolFixPin
{
    int                      bug{};
    std::string              source;
    std::string              java;
    std::string              qtrocket;
    std::string              rule;
    std::vector<std::string> files;
};

/// A design as index.json lists it.
struct MaterialIndexDesignPin
{
    std::string design;
    std::string kind;
    std::string file;
    /// The document that holds it.
    std::string pins;
    /// The example whose values an example's re-save has (empty for any other design).
    std::string sameAs;
};

/// The family.
struct Figure3DMaterialPins
{
    int                                  schemaVersion{};
    std::string                          openrocketCommit;
    std::vector<MaterialIndexDesignPin>  index;
    std::vector<MaterialClassDefaultPin> classDefaults;
    std::vector<MaterialMotorDefaultPin> motorDefaults;
    MaterialConstantsPin                 constants;
    std::vector<MaterialToolFixPin>      toolFixes;
    /// The probe's statistics: the designs' decals by edge mode, and the images whose bytes could
    /// not be read ("<design>: <name> (<exception>)").
    std::map<std::string, std::size_t, std::less<>> edgeModes;
    std::vector<std::string>                        missingImages;
    /// The documents of the designs, by design name (a re-save with "sameAs" has none: design()).
    std::map<std::string, MaterialDesignPin, std::less<>> documents;
    std::vector<MaterialCasePin>                          cases;
    std::vector<MaterialToolFixEntriesPin>                caseToolFixes;

    /// The document of the design @p name (the example's for a re-save with "sameAs"), or null.
    [[nodiscard]] const MaterialDesignPin* design(std::string_view name) const;

    /// The case @p name, or null.
    [[nodiscard]] const MaterialCasePin* findCase(std::string_view name) const;

    /// The defaults of the class @p className, or null.
    [[nodiscard]] const MaterialClassDefaultPin* classDefault(std::string_view className) const;

    /// The material of a motor of the manufacturer @p manufacturer, or null.
    [[nodiscard]] const MaterialMotorDefaultPin* motorDefault(std::string_view manufacturer) const;
};

/// Interprets a design's parsed document (ErrorCode::PARSE, with the place, when a member is
/// missing or of the wrong type, the schema is another, a name is none the README lists, or a
/// fix's pointers and the Java values do not match).
[[nodiscard]] Result<MaterialDesignPin> parseFigure3DMaterialDesign(const nlohmann::json& document);

/// Interprets parsed cases.json, its cases and its fixes' pointers.
[[nodiscard]] Result<
    std::pair<std::vector<MaterialCasePin>, std::vector<MaterialToolFixEntriesPin>>>
parseFigure3DMaterialCases(const nlohmann::json& document);

/// Reads the family from @p directory: index.json, every document it names and cases.json
/// (ErrorCode::PARSE also when a document does not match the index).
[[nodiscard]] Result<Figure3DMaterialPins> loadFigure3DMaterialPins(
    const std::filesystem::path& directory);

/// tests/data/goldens/gui/figure3d-materials/, read and interpreted once per test process.
[[nodiscard]] const Result<Figure3DMaterialPins>& figure3DMaterialPins();

/// tests/data/goldens/gui/figure3d-materials/, the family's directory.
[[nodiscard]] std::filesystem::path figure3DMaterialPinsDirectory();

/// Reads @p directory's index.json and the document of the design @p design alone (an example's
/// re-save with "sameAs": its example's document), neither cases.json nor any other design's
/// document (a test of one design parses its own file): the Figure3DMaterialPins of that design,
/// whose index, defaults, constants and fixes are the family's, whose documents hold that one
/// document (design() finds it by the design's name and, for a re-save, by its example's) and whose
/// cases are empty. The document is checked against the index as loadFigure3DMaterialPins() checks
/// it; the fixes' "files" are not (that takes every document). ErrorCode::NOT_FOUND for a design
/// the index does not list, ErrorCode::PARSE as loadFigure3DMaterialPins().
[[nodiscard]] Result<Figure3DMaterialPins> loadFigure3DMaterialDesignPins(
    const std::filesystem::path& directory, std::string_view design);

/// Reads @p directory's index.json and cases.json alone, no design's document: the family's index,
/// defaults, constants, fixes and cases (the cases' fixes' "files" are not checked).
[[nodiscard]] Result<Figure3DMaterialPins> loadFigure3DMaterialCasePins(
    const std::filesystem::path& directory);

}  // namespace QtRocket::Test

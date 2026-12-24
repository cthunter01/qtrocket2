#pragma once

#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "QtRocket/file/svg/SvgBuilder.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket
{

class RocketComponent;
class SvgExportOptions;

/// The SVG parts export: the parts of a design drawn on one sheet for cutting (OpenRocket's swing
/// gui/export/SVGRocketPartsExporter, named after the CsvExport precedent). OpenRocket keeps the
/// class in its Swing module although it uses nothing of Swing; QtRocket keeps it in the core,
/// beside the exporters whose drawings it lays out, so that the GUI (File > Export as > SVG, the
/// components' popup and the configuration dialog's menu) and the golden tests share it.
///
/// What the export offers (collectExportableComponents()): the components of a design, in tree
/// order, that are of a kind it draws (fin sets, body tubes, transitions and nose cones, rail
/// buttons, launch lugs, tube fin sets and the ring components: inner tubes, tube couplers, engine
/// blocks, centering rings and bulkheads) or an assembly (the rocket, a stage, a parallel stage, a
/// pod set), which brings the parts of its subtree. These are the rows OpenRocket's "SVG Export
/// Options" dialog offers.
///
/// What it draws (collectParts()): the components given, in their order, each followed by its
/// subtree, depth first; each component once (Java keeps a set of the components processed, which
/// compares their ids), so that a component selected with an ancestor comes where it comes first.
/// A component of a kind that is drawn makes one part, by Java's order of the kind tests: a ring
/// component, a body tube, a launch lug or a tube fin set a TUBE (TubeSvgExporter: its side view
/// and its back view), a fin set a FIN_SET (FinSvgExporter: one fin), a nose cone or a transition
/// a PROFILE (ProfileSvgExporter: its side profile with its shoulders), a rail button a
/// RAIL_BUTTON (RailButtonSvgExporter). Nothing else is drawn: mass components, parachutes,
/// streamers and shock cords make no part; a part is one profile of the component, never
/// multiplied by its instances (a fin set's fins, an inner tube's cluster, a pod set's pods), and
/// the holes of the motor mounts are not cut into the rings. Hidden components and the components
/// of inactive stages are drawn as the others.
///
/// A part's size (Part::width and Part::height, in m) is that of its exporter's bounds, taken when
/// the part is made: a tube's TubeSvgExporter::calculateBounds() for its length, a fin set's
/// FinSvgExporter::calculateBounds(), a profile's ProfileSvgExporter::calculateBounds() width and
/// twice its getMaxAbsY(), a rail button's RailButtonSvgExporter::calculateBounds(). Its label is
/// the component's name, taken then too.
///
/// The layout (buildSheet(), exportText(), exportTo()), in m: the row width is the larger of
/// 0.35 m and the largest width or height of a part plus 0.07 m (twice the padding and 0.05 m).
/// The parts go from left to right in their order, each in a tile of its size with a padding of
/// 0.01 m on every side and, when the labels are shown, 0.005 m more below it for its label. A part
/// whose tile and one part spacing after it would reach beyond the row width, and that is not the
/// first of its row, starts a new row, below the row's tallest tile and one part spacing. A part is
/// drawn with the top left corner of its bounds at its tile's corner plus the padding: a tube and a
/// profile centred on the middle of the part's height, a fin set and a rail button moved by their
/// bounds' smallest x and y, a profile by its smallest x (the bug fix below). A label is drawn when
/// the labels are shown and the name is not blank after Java's String.trim() (Strings::trim()):
/// the name as it is, 3 mm high, in the options' label colour, centred under the part (anchor
/// "middle"), its baseline 2 mm and 3 mm below the part's height.
///
/// OpenRocket bug 188 (fixed): Java draws a profile at its tile's corner although its bounds start
/// left of it when the transition, or a flipped nose cone (a tail cone), has a fore shoulder
/// (SVGRocketPartsExporter.java:246-256, with ProfileSvgExporter.java:78-91, which draws the fore
/// shoulder from the origin minus its length): the shoulder lies in the padding or over the part
/// before it, and the label sits off the middle of what is drawn (the profile and its fore
/// shoulder) by the shoulder's length, off the profile's own middle by half of it. QtRocket
/// moves the profile right by its bounds' left edge (ProfileSvgExporter::Bounds::getMinX(), 0
/// without a fore shoulder), as Java moves a fin set and a rail button by theirs: the part fills
/// its tile, and its label is centred under it.
///
/// OpenRocket bug 189 (fixed): Java adds the part spacing after a part only when it is not the
/// first of its row (SVGRocketPartsExporter.java:103, cursorX += width + (cursorX > 0 ?
/// partSpacing : 0)): the first two tiles of every row touch, their parts the padding (20 mm)
/// apart, and the others are one part spacing further apart. QtRocket adds the part spacing after
/// every part. The test for a new row is Java's: a part stays on the row when its tile and one part
/// spacing after it fit in the row width.
///
/// Differences from Java, none of which changes a drawn value:
/// - Components are named by their ids, in and out (RocketComponent::getId()), and looked up in
///   the subtree of the root given (RocketComponent::findComponent()): a Part holds its
///   component's id, where Java's renderer holds the component. An id that is not in the subtree
///   is skipped, as Java skips a null component. Java's collectExportableComponents() and
///   export(document) start at the document's rocket, the functions here at the root given (the
///   rocket for a design). The ids of a tree are unique (the .ork loader refuses a duplicate).
/// - Failures are a Result: no part to draw is ErrorCode::NOT_FOUND with Java's message
///   kNoExportableComponents (Java throws an IllegalStateException, which OpenRocket's GUI shows
///   as "This design does not contain components to export."), and a file that cannot be
///   written ErrorCode::IO (SvgBuilder::writeToFile(); Java throws a TransformerException).
/// - The functions are static (Java's are methods of a class without state).
/// - QtRocket's additions: Part's id, shape and public values (Java's Part keeps its values
///   private), buildSheet() and exportText() (the sheet in memory: SvgBuilder's document model
///   and text), and exportsAnyPart(), the rule by which the components' popup and the
///   configuration dialog's menu enable "Export as SVG" (OpenRocket bug 191, fixed in the GUI:
///   Java's action asks for a shorter list of kinds than the export draws).
class SvgRocketPartsExporter
{
public:
    SvgRocketPartsExporter() = delete;

    /// The padding around each part, in m (Java: PART_PADDING).
    static constexpr double kPartPadding = 0.01;
    /// The narrowest row, in m (Java: DEFAULT_ROW_WIDTH).
    static constexpr double kDefaultRowWidth = 0.35;
    /// What a row is wider than the largest part besides twice the padding, in m (Java's literal
    /// 0.05 in calculateRowWidth()).
    static constexpr double kRowWidthMargin = 0.05;
    /// The height of a label's text, in mm (Java: LABEL_FONT_SIZE_MM).
    static constexpr double kLabelFontSizeMm = 3.0;
    /// The space between a part and its label, in m (Java: LABEL_SPACING).
    static constexpr double kLabelSpacing = 0.002;
    /// The message of an export without a part (Java's IllegalStateException's).
    static constexpr std::string_view kNoExportableComponents = "No exportable components found.";

    /// How a part is drawn: Java's factories of Part.
    enum class PartShape
    {
        TUBE,         ///< fromTube(): TubeSvgExporter's side and back views
        FIN_SET,      ///< fromFinSet(): FinSvgExporter's fin
        PROFILE,      ///< fromProfile(): ProfileSvgExporter's side profile and shoulders
        RAIL_BUTTON,  ///< fromRailButton(): RailButtonSvgExporter's three rectangles
    };

    /// One part of the sheet (Java: SVGRocketPartsExporter.Part), made from one component. The
    /// values are taken when the part is made; the drawing reads the component again by its id.
    struct Part
    {
        /// The component the part draws.
        Uuid componentId;
        /// How it is drawn.
        PartShape shape{PartShape::TUBE};
        /// The width of its drawing, in m.
        double width{0.0};
        /// The height of its drawing, in m.
        double height{0.0};
        /// The component's name (getName()).
        std::string label;
        /// The smallest x of the bounds, which the drawing of a fin set, a profile and a rail
        /// button is moved right by (0 for a tube, and for a profile without a fore shoulder).
        double boundsMinX{0.0};
        /// The smallest y of the bounds, which the drawing of a fin set and a rail button is moved
        /// down by (0 for a tube and a profile).
        double boundsMinY{0.0};
        /// A tube's length (getLength()), which its views are drawn for; 0 for the other shapes.
        double length{0.0};
    };

    /// The components of the subtree of @p root (@p root included) the export offers, in tree
    /// order (depth first, a component before its children): those of a kind it draws and every
    /// assembly (see the class comment). Java: collectExportableComponents(document).
    [[nodiscard]] static std::vector<Uuid> collectExportableComponents(const RocketComponent& root);

    /// The parts of the subtree of @p root (@p root included), in tree order. Java:
    /// collectParts(document).
    [[nodiscard]] static std::vector<Part> collectParts(const RocketComponent& root);

    /// The parts of the components @p componentIds of the subtree of @p root, each followed by its
    /// subtree, each component once (see the class comment); none for no id. Java:
    /// collectParts(components).
    [[nodiscard]] static std::vector<Part> collectParts(const RocketComponent& root,
                                                        std::span<const Uuid>  componentIds);

    /// Whether @p component or a component of its subtree makes a part (the kinds collectParts()
    /// draws): the rule of the "Export as SVG" action of the components' popup and of the
    /// configuration dialog's menu, QtRocket's (OpenRocket bug 191: see the class comment).
    [[nodiscard]] static bool exportsAnyPart(const RocketComponent& component);

    /// The sheet of the parts of @p componentIds (collectParts()) laid out with @p options (see
    /// the class comment), not yet finalized (SvgBuilder::text() and writeToFile() finalize it);
    /// ErrorCode::NOT_FOUND (kNoExportableComponents) when there is no part. QtRocket's: the
    /// steps of Java's export(components) before it writes the file.
    [[nodiscard]] static Result<SvgBuilder> buildSheet(const RocketComponent&  root,
                                                       std::span<const Uuid>   componentIds,
                                                       const SvgExportOptions& options);

    /// The text of buildSheet()'s sheet (SvgBuilder::text()), or its error. QtRocket's: Java's
    /// export(components) without the file.
    [[nodiscard]] static Result<std::string> exportText(const RocketComponent&  root,
                                                        std::span<const Uuid>   componentIds,
                                                        const SvgExportOptions& options);

    /// Writes buildSheet()'s sheet to @p destination (SvgBuilder::writeToFile()): its error, or
    /// ErrorCode::IO when the file cannot be written. Java: export(components, destination,
    /// options).
    [[nodiscard]] static Result<void> exportTo(const RocketComponent&       root,
                                               std::span<const Uuid>        componentIds,
                                               const std::filesystem::path& destination,
                                               const SvgExportOptions&      options);

    /// exportTo() of the whole subtree of @p root (its id alone). Java: export(document,
    /// destination, options), which OpenRocket's GUI never reaches.
    [[nodiscard]] static Result<void> exportTo(const RocketComponent&       root,
                                               const std::filesystem::path& destination,
                                               const SvgExportOptions&      options);
};

}  // namespace QtRocket

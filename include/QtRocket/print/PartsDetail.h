#pragma once

#include <set>
#include <span>
#include <vector>

#include "QtRocket/print/PageSize.h"
#include "QtRocket/print/PartsDetailTexts.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/ReportTextMeasurer.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

// The comment is formatted by hand: the markers of the OpenRocket bugs stay on one line each,
// unbroken, so that they are found when the bugs get their numbers.
// clang-format off
/// The parts detail of Print design info ("Parts detail"): OpenRocket's
/// PartsDetailVisitorStrategy (swing gui/print/visitor/PartsDetailVisitorStrategy.java) as pages
/// of PrintItems, Qt-free. The GUI paints the items into the PDF and each component's icon into
/// its ICON item's place.
///
/// create() lays the report out on a ReportFlow as the visitor writes it to its iText Document:
/// - the title, big and bold;
/// - the rocket's components in tree order, depth first. A stage, a pod set or a booster set
///   (a ComponentAssembly) is a line of the page, its type name, ": " and its name, indented by
///   10 points for each level below the stages. It is a phrase on a line that stays open
///   (ReportFlow::addPhrase()), behind a tab (ReportFlow::addTab()), so an assembly without a
///   part of its own shares its line with the assembly that follows: "Stage: Empty" and then
///   "Stage: Next" are printed one behind the other, and a pod set's line after a booster set's
///   without a part between them starts at its own indent, over the other's text. That is how
///   iText treats what OpenRocket gives it, and QtRocket keeps it;
/// - the parts below an assembly, down to the next assembly, are the rows of a grid of seven
///   equal columns as wide as the page between its margins: the icon, the name over two columns
///   (with the manufacturer and part number of a component made from a preset below it, small),
///   the material with its density, a cell that depends on the kind (the diameters, a nose
///   cone's shape, a fin set's thickness, a streamer's strip, a parachute's line count), the
///   length and the mass. A parachute has a second row for its shroud lines. A name is indented
///   by 10 points for each level below a stage's own parts. Lengths are in the default length
///   unit, masses in the default mass unit, a density in the default unit of its material's
///   type;
/// - the grid stays the current one after an assembly's own parts: a part that follows a pod
///   set among its siblings is a row of the pod set's grid (as in OpenRocket).
///
/// OpenRocket bug (to be numbered): The parts detail ignores the stage selection
/// OpenRocket's visitor takes the stages ticked in the print dialog and never reads them: every
/// stage is printed. QtRocket skips a stage (an AxialStage, a ParallelStage among them) whose
/// stage number is not in the set with everything below it: neither its line nor a part or an
/// assembly under it is printed, a ticked stage below it included. An empty set prints the
/// title alone (AbstractPrintStrategy::shouldPrintStage()).
///
/// OpenRocket bug (to be numbered): Printing switches the application to the light theme and can leave it there; the parts detail's icons follow the theme
/// OpenRocket takes a part's icon from ComponentIcons, whose images are those of the theme the
/// application is in while it prints. An ICON item here holds the component's kind alone
/// (PrintItem::iconKind()): which image is painted is the GUI's, and it paints the light
/// theme's icon whatever the application's theme, switching nothing.
// clang-format on
class PartsDetail
{
public:
    /// How large an icon is printed: this part of its pixel size, in points
    /// (PartsDetailVisitorStrategy.iconToImage(): scaleToFit() to 0.6 of the icon's width and
    /// height, in a cell of 0.6 of its height). partsDetailIconSize() has the pixel sizes.
    static constexpr float kIconScale = 0.6F;

    /// How far an assembly's line and a part's name are indented for each level, in points.
    static constexpr float kLevelIndent = 10.0F;

    /// The parts detail of @p rocket on pages of @p pageSize (the plan's page: the paper in its
    /// orientation), with the stages @p stages (the stage numbers ticked for the item; the
    /// class comment has the rule), its texts measured by @p measurer and labelled with
    /// @p texts. Nothing of the rocket is changed, and nothing of it is kept: the report holds
    /// values.
    ///
    /// An Error (INVALID_ARGUMENT) for a page that leaves no room between the reports' margins
    /// (a width or a height that is not finite or not above twice ReportFlow::kMargin).
    [[nodiscard]] static Result<PartsDetail> create(const Rocket&             rocket,
                                                    const std::set<int>&      stages,
                                                    const PageSize&           pageSize,
                                                    const ReportTextMeasurer& measurer,
                                                    const PartsDetailTexts&   texts = {});

    /// The report's pages, each its items in the order they were laid out; at least the one
    /// with the title.
    [[nodiscard]] std::span<const std::vector<PrintItem>> pages() const noexcept { return m_pages; }

    /// The page size the report was laid out for.
    [[nodiscard]] const PageSize& pageSize() const noexcept { return m_pageSize; }

private:
    PartsDetail() = default;

    PageSize                            m_pageSize;
    std::vector<std::vector<PrintItem>> m_pages;
};

}  // namespace QtRocket

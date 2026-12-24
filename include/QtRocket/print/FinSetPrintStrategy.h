#pragma once

#include <memory>
#include <set>
#include <vector>

namespace QtRocket
{

class FinSet;
class PrintSettings;
class PrintableFinSet;
class RocketComponent;

/// What OpenRocket's Swing gui/print/visitor/FinSetPrintStrategy decides: which fin sets get a
/// template, in which order, and with which colours. Unlike the other template strategies it
/// prints only the fin sets of the chosen stages (AbstractPrintStrategy::shouldPrintStage()).
/// Its rendering (a part that fits a page to the page-fit layout, a larger one tiled at once) is
/// AbstractPrintStrategy's, which TemplatePrintPlan does. A namespace of functions, as
/// CenteringRingStrategy.
///
/// The component pointers goDeep() returns belong to the rocket it was given: they are for use
/// at once, before the next change of the design.
namespace FinSetPrintStrategy
{

/// writeToDocument(root), which calls goDeep(root.getChildren()): the fin sets below @p root in
/// order, depth first through @p root's children, a FinSet taken where it is met and not entered,
/// every other component's children visited; of every stage (render() filters them).
[[nodiscard]] std::vector<const FinSet*> goDeep(const RocketComponent& root);

/// render(finSet): the template of @p finSet when its stage is among @p stages
/// (shouldPrintStage(finSet.getStageNumber())), else null: no template, as Java's render() does
/// nothing then (none for an empty set). The template is filled and outlined in @p settings'
/// template colours (Java's TemplateProperties, which PrintDialog sets from the print settings
/// before it prints).
[[nodiscard]] std::unique_ptr<PrintableFinSet> render(const FinSet&        finSet,
                                                      const std::set<int>& stages,
                                                      const PrintSettings& settings);

}  // namespace FinSetPrintStrategy

}  // namespace QtRocket

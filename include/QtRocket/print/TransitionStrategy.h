#pragma once

#include <memory>
#include <vector>

namespace QtRocket
{

class AbstractPrintable;
class RocketComponent;
class Transition;

/// What OpenRocket's Swing gui/print/visitor/TransitionStrategy decides: which nose cones or
/// which transitions get a template, in which order, and which template each gets. Java's class
/// prints either the nose cones (its noseCones flag) or the other transitions, and ignores the
/// stages it is given; its rendering (a part that fits a page to the page-fit layout, a larger
/// one tiled at once) is AbstractPrintStrategy's, which TemplatePrintPlan does. A namespace of
/// functions, as CenteringRingStrategy.
///
/// The component pointers goDeep() returns belong to the rocket it was given: they are for use
/// at once, before the next change of the design.
namespace TransitionStrategy
{

/// writeToDocument(root), which calls goDeep(root.getChildren()): the components below @p root
/// that get a template, in order, depth first through @p root's children: with @p noseCones, every
/// NoseCone, which is not entered; without it, every other Transition, which is not entered, and
/// no nose cone (nor anything inside one). Every other component's children are visited, a
/// Transition's too when @p noseCones is set (Java's third branch). Every stage's: the strategy
/// ignores stages. Java's writeToDocument() returns whether a template was rendered, which is
/// whether this is not empty.
[[nodiscard]] std::vector<const Transition*> goDeep(const RocketComponent& root, bool noseCones);

/// render(component): the template of @p transition, a PrintableNoseCone for a NoseCone, else a
/// PrintableTransition.
[[nodiscard]] std::unique_ptr<AbstractPrintable> render(const Transition& transition);

}  // namespace TransitionStrategy

}  // namespace QtRocket

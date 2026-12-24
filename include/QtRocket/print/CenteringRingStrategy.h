#pragma once

#include <memory>
#include <vector>

namespace QtRocket
{

class CenteringRing;
class InnerTube;
class PrintableCenteringRing;
class RocketComponent;

/// What OpenRocket's Swing gui/print/visitor/CenteringRingStrategy decides: which centering rings
/// get a template, in which order, and which motor mount tubes each ring's template has holes
/// for. Its rendering (whether a template fits a page, the page-fit layout or the tiling) is
/// AbstractPrintStrategy's, which the page layout of the print plan holds; Java's class of an
/// iText document and writer is a namespace of functions here, as other Java classes whose state
/// is only their caller's (TransitionShapes).
///
/// The component pointers these functions return belong to the rocket they were given: they are
/// for use at once, before the next change of the design.
namespace CenteringRingStrategy
{

/// writeToDocument(root), which calls goDeep(root.getChildren()): the centering rings below
/// @p root that get a template, in order: depth first through @p root's children, a ring
/// rendered where it is met (a ring holds no children), every other component's children
/// visited in their order. The rings of every stage: the strategy prints regardless of stages.
[[nodiscard]] std::vector<const CenteringRing*> goDeep(const RocketComponent& root);

/// render(ring): the template of @p ring with the holes of findMotorMount(ring)
/// (PrintableCenteringRing.create()).
[[nodiscard]] std::unique_ptr<PrintableCenteringRing> render(const CenteringRing& ring);

/// findMotorMount(rc): the inner tubes that @p ring physically supports, among the ring's
/// siblings only, in their order: the siblings that are InnerTubes and overlap the ring
/// (overlaps()). None for a ring without a parent (Java would throw a NullPointerException; the
/// print plan never asks for one).
[[nodiscard]] std::vector<const InnerTube*> findMotorMount(const CenteringRing& ring);

/// overlaps(one, two): whether the ring @p one and the tube @p two overlap along the axis, their
/// fronts at getAxialOffset(AxialMethod::ABSOLUTE) and their backs a length behind.
///
/// Fix (the user's decision U-M8-3 of 2026-12-23): OpenRocket bug 198: Java asks whether the
/// ring's front or its back lies within the tube (CenteringRingStrategy.java:89-102), so a ring
/// longer than its tube, which encloses it, finds no mount and its template loses the tube's
/// holes (a cluster's become one hole at the centre). Here the two intervals intersect: the
/// ring's front is not behind the tube's back and the ring's back is not before the tube's
/// front, both ends included. Every overlap Java finds is still one.
[[nodiscard]] bool overlaps(const CenteringRing& one, const InnerTube& two);

}  // namespace CenteringRingStrategy

}  // namespace QtRocket

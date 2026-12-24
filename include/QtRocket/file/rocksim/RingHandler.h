#pragma once

#include <concepts>
#include <string_view>

#include "QtRocket/file/rocksim/PositionDependentHandler.h"
#include "QtRocket/file/rocksim/StageHandler.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/rocket/CenteringRing.h"
#include "QtRocket/rocket/RingComponent.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

class DocumentLoadingContext;
class RocketComponent;

/// Reads a <Ring> element of RockSim (OpenRocket's file/rocksim/importt/RingHandler): RockSim's
/// one element for centering rings, bulkheads, engine blocks, sleeves and tube couplers, which
/// its <UsageCode> tells apart.
///
/// The type is known only once the element has been read, so the handler reads it into a
/// centering ring that is in no tree (kept by the handler) and decides at the end. closeElement()
/// reads, after PositionDependentHandler's elements (<Xb>, <LocationMode>), in RockSim's units
/// (RingHandler.java:178-202):
/// - <OD> and <ID>, millimetres: the outer and inner radii (half the diameters), as they are;
/// - <Len>, millimetres: the length;
/// - <Material>: the name of the material, which BaseHandler::endHandler() gives the ring;
/// - <UsageCode>: what the ring is (see endHandler()).
/// A number that cannot be read gives BaseHandler::couldNotConvert()'s warning. Every element is
/// plain text.
///
/// endHandler(), after PositionDependentHandler's (the material, and the place of the ring, which
/// is in no tree: it takes the offset as its position), makes the component of the usage code
/// (RingHandler.java:303-344) and attaches it to the parent when the parent takes one
/// (BaseHandler::attach(): Java's warning "<Java class name> can not be attached to <parent>,
/// ignoring component." otherwise, and the loader's bounds):
/// - 1: a bulkhead (asBulkhead()), 2: an engine block (asEngineBlock()), 4: a tube coupler
///   (asTubeCoupler()), each a new component that takes the ring's values (copyValues()): its
///   radii, length, name, mass and CG overrides, axial method and offset, and material; not its
///   colour, nor its appearance, as in OpenRocket;
/// - 0 (a centering ring), 3 (a sleeve) and any other code: the ring itself (asCenteringRing()).
/// A component that is not attached goes, as OpenRocket's goes to the garbage collector; the ring
/// that becomes another component stays the handler's (getComponent()).
///
/// Deviations from OpenRocket:
/// - Every number is read by BaseHandler::parseDouble(), which refuses a NaN and an infinity as a
///   text that is no number (decision L3 of the .ork loader). OpenRocket stores them.
/// - The depth (BaseHandler::getDepth()) and the loader's bounds of BaseHandler; Java's
///   IllegalArgumentException for a null parent cannot happen (it is a reference).
/// - asCenteringRing() does nothing when the ring is already in the tree (Java's addChild() would
///   refuse to add it a second time with an IllegalArgumentException); a load calls it once.
class RingHandler final : public PositionDependentHandler
{
public:
    /// The handler of a <Ring> of the parent @p theParent, at the depth @p depth (that of a part
    /// of a stage unless given), of a file loaded with @p context; both must outlive the handler.
    /// Nothing goes to @p warnings here: the component is attached at the end.
    RingHandler(const DocumentLoadingContext& context, RocketComponent& theParent,
                WarningSet& warnings, int depth = StageHandler::kPartDepth);

    /// Plain text, for every element.
    [[nodiscard]] Result<ElementHandler*> openElement(std::string_view  element,
                                                      const Attributes& attributes,
                                                      WarningSet&       warnings) override;

    /// Reads the elements of the ring after PositionDependentHandler's (see the class comment);
    /// fails only as PositionDependentHandler does, for an <Xb> or a <LocationMode> that is no
    /// number.
    [[nodiscard]] Result<void> closeElement(std::string_view element, const Attributes& attributes,
                                            std::string_view content,
                                            WarningSet&      warnings) override;

    /// PositionDependentHandler's, then the component of the usage code (see the class comment).
    /// Never fails.
    [[nodiscard]] Result<void> endHandler(std::string_view element, const Attributes& attributes,
                                          std::string_view content, WarningSet& warnings) override;

    /// The ring this handler reads into (Java: getComponent(), the field ring), whatever it
    /// becomes.
    [[nodiscard]] CenteringRing& getComponent() override;

    /// Material::Type::BULK.
    [[nodiscard]] Material::Type getMaterialType() const override;

    /// Attaches the ring itself to the parent, as a centering ring (Java: asCenteringRing()).
    void asCenteringRing(WarningSet& warnings);

    /// Attaches a bulkhead of the ring's values to the parent (Java: asBulkhead()).
    void asBulkhead(WarningSet& warnings);

    /// Attaches a tube coupler of the ring's values to the parent (Java: asTubeCoupler()).
    void asTubeCoupler(WarningSet& warnings);

    /// Attaches an engine block of the ring's values to the parent (Java: asEngineBlock()).
    void asEngineBlock(WarningSet& warnings);

private:
    /// Reads @p element, whose text is @p content, if it is one of the ring's; false when its
    /// number cannot be read (Java: the NumberFormatException).
    [[nodiscard]] bool closeRingElement(std::string_view element, std::string_view content);

    /// A new component of the class @p C with the ring's values, attached to the parent when the
    /// parent takes it (asBulkhead(), asTubeCoupler(), asEngineBlock()).
    template <std::derived_from<RingComponent> C>
    void attachAs(WarningSet& warnings);

    /// Copies the values of the ring to @p result (Java: copyValues()).
    void copyValues(RingComponent& result);

    /// The OpenRocket Ring, kept by the handler until it is attached as a centering ring.
    CenteringRing* m_ring{nullptr};
    /// The parent component.
    RocketComponent* m_parent;
    /// The parsed Rocksim UsageCode.
    int m_usageCode{0};
};

}  // namespace QtRocket

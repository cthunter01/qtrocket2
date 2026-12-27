#pragma once

#include <memory>
#include <vector>

#include "QtRocket/file/rocksim/export/AttachableParts.h"
#include "QtRocket/file/rocksim/export/BasePartDto.h"

namespace QtRocket
{

class RockSimExportContext;
class RockSimXmlWriter;
class RocketComponent;
class Transition;

/// A common ancestor class for nose cones and transitions (OpenRocket's
/// file/rocksim/export/AbstractTransitionDTO), responsible for adapting a Transition of the
/// design to a RockSim transition: after the base part's fields, ShapeCode
/// (RockSimNoseConeCode), ConstructionType (0 for a filled shape, 1 for a hollow one),
/// WallThickness (getThickness(), in mm), ShapeParameter (of a POWER, HAACK or PARABOLIC shape;
/// 0 for the others) and the element AttachedParts with the parts made for the component's
/// children.
///
/// The children are taken in their order, each by the first of Java's instanceof tests it meets
/// (AbstractTransitionDTO.java:91-122): InnerTube, BodyTube, Transition, EngineBlock,
/// TubeCoupler, CenteringRing, Bulkhead, Parachute, Streamer, MassObject, FreeformFinSet,
/// FinSet. An inner tube is attached by InnerBodyTubeDto::attachTo() (a cluster as its tubes)
/// and a tube coupler by TubeCouplerDto::attachTo() (the coupler's ring and, after it, the parts
/// of the coupler's children, in this transition). A design holds neither a body tube nor a
/// transition nor a fin set that is not freeform in a transition (Transition::isCompatible()
/// admits internal components and freeform fin sets): those three branches are Java's, kept.
/// These are all the kinds a transition admits; a child of another kind would be left out with
/// the warning RockSimExportContext::componentLeftOut(), where Java leaves it out without a
/// word. Before a child's part is made the context is asked for the warning of an override that
/// covers the child's subcomponents (RockSimExportContext::warnOfSubcomponentOverride()).
///
/// Making the data transfer object may change the component it is made from (a tube coupler
/// places its children absolutely), which is why the constructor takes it without const:
/// RockSimSaver exports a copy of the design's rocket.
class AbstractTransitionDto : public BasePartDto, public AttachableParts
{
public:
    /// Adds @p part to the end of the attached parts.
    void addAttachedPart(std::unique_ptr<BasePartDto> part) final;

    /// The attached parts, in their order.
    [[nodiscard]] const std::vector<std::unique_ptr<BasePartDto>>& getAttachedParts()
        const noexcept final
    {
        return m_attachedParts;
    }

protected:
    /// A transition with Java's defaults (AbstractTransitionDTO.java:36-43): ShapeCode 1,
    /// ConstructionType 1, no wall thickness, no shape parameter, nothing attached.
    explicit AbstractTransitionDto(RockSimExportContext& context);

    /// Conversion constructor: the fields of @p nc and the parts of its children, which get the
    /// serial numbers after its own.
    AbstractTransitionDto(Transition& nc, RockSimExportContext& context);

    /// The base part's fields, then ShapeCode, ConstructionType, WallThickness, ShapeParameter
    /// and AttachedParts.
    void writeFields(RockSimXmlWriter& writer) const override;

private:
    /// Attaches the part of the child @p child, by Java's order of the kinds.
    void addChild(RocketComponent& child, RockSimExportContext& context);

    int                                       m_shapeCode{1};
    int                                       m_constructionType{1};
    double                                    m_wallThickness{0.0};
    double                                    m_shapeParameter{0.0};
    std::vector<std::unique_ptr<BasePartDto>> m_attachedParts;
};

}  // namespace QtRocket

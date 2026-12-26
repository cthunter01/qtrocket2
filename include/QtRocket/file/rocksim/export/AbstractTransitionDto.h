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
/// FinSet. A child of a kind Java has no test for makes no part, as in Java. A design holds
/// neither a body tube nor a transition in a transition (Transition::isCompatible() admits
/// internal components and freeform fin sets): those two branches are Java's, kept.
///
/// Not ported yet: the branches of the kinds other than BodyTube and Transition report their
/// Java class to the context (RockSimExportContext::reportUnported()), and the export fails.
///
/// Making the data transfer object may change the component it is made from (with the later
/// parts of the export: a tube coupler places its children absolutely), which is why the
/// constructor takes it without const: RockSimSaver exports a copy of the design's rocket.
class AbstractTransitionDto : public BasePartDto, public AttachableParts
{
public:
    /// Adds @p part to the end of the attached parts.
    void addAttachedPart(std::unique_ptr<BasePartDto> part) final;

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

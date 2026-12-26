#pragma once

#include <memory>
#include <string_view>
#include <vector>

#include "QtRocket/file/rocksim/export/AttachableParts.h"
#include "QtRocket/file/rocksim/export/BasePartDto.h"

namespace QtRocket
{

class BodyTube;
class InnerTube;
class RockSimExportContext;
class RockSimXmlWriter;
class RocketComponent;

/// The RockSim XML element of a body tube, <BodyTube> (OpenRocket's
/// file/rocksim/export/BodyTubeDTO): after the base part's fields, OD and ID (the outer and
/// inner diameters, in mm), IsMotorMount (0 or 1), MotorDia (the motor mount diameter, in mm),
/// EngineOverhang (in mm), IsInsideTube (0 for a body tube) and the element AttachedParts with
/// the parts made for the tube's children.
///
/// A body tube that is a motor mount registers its serial number with the export's context
/// (RockSimExportContext::registerMotorMount()), from which a simulation's engines name it.
///
/// The children are taken in their order, each by the first of Java's instanceof tests it meets
/// (BodyTubeDTO.java:120-164): InnerTube, BodyTube, Transition, EngineBlock, TubeCoupler,
/// CenteringRing, Bulkhead, LaunchLug, Streamer, Parachute, MassObject, FreeformFinSet, FinSet,
/// TubeFinSet, PodSet, ParallelStage. A child of a kind Java has no test for (a rail button)
/// makes no part, as in Java. A design holds neither a body tube nor a transition in a body tube
/// (BodyTube::isCompatible() refuses them): those two branches are Java's, kept.
///
/// Not ported yet: the branches of the kinds other than BodyTube and Transition report their
/// Java class to the context (RockSimExportContext::reportUnported()), and the export fails.
///
/// Making the data transfer object may change the component it is made from (with the later
/// parts of the export: a pod set and a parallel stage are split into their instances), which is
/// why the constructor takes it without const: RockSimSaver exports a copy of the design's
/// rocket.
class BodyTubeDto : public BasePartDto, public AttachableParts
{
public:
    /// Copy constructor: the fields of @p theORBodyTube and the parts of its children, which get
    /// the serial numbers after its own.
    BodyTubeDto(BodyTube& theORBodyTube, RockSimExportContext& context);

    /// Adds @p part to the end of the attached parts.
    void addAttachedPart(std::unique_ptr<BasePartDto> part) final;

protected:
    /// Copy constructor for the subclass of an inner tube (Java: BodyTubeDTO(InnerTube,
    /// RockSimExportContext), "used by subclasses"): the base part of @p theORInnerTube alone;
    /// the tube's own fields keep Java's defaults (0) and nothing is attached.
    BodyTubeDto(const InnerTube& theORInnerTube, RockSimExportContext& context);

    /// "BodyTube".
    [[nodiscard]] std::string_view elementName() const noexcept override;

    /// The base part's fields, then OD, ID, IsMotorMount, MotorDia, EngineOverhang, IsInsideTube
    /// and AttachedParts.
    void writeFields(RockSimXmlWriter& writer) const override;

private:
    /// Attaches the part of the child @p child, by Java's order of the kinds.
    void addChild(RocketComponent& child, RockSimExportContext& context);

    double                                    m_od{0.0};
    double                                    m_id{0.0};
    int                                       m_isMotorMount{0};
    double                                    m_motorDia{0.0};
    double                                    m_engineOverhang{0.0};
    int                                       m_isInsideTube{0};
    std::vector<std::unique_ptr<BasePartDto>> m_attachedParts;
};

}  // namespace QtRocket

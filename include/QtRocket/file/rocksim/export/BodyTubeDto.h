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
/// TubeFinSet, PodSet, ParallelStage. An inner tube is attached by InnerBodyTubeDto::attachTo()
/// (a cluster as its tubes) and a tube coupler by TubeCouplerDto::attachTo() (the coupler's ring
/// and, after it, the parts of the coupler's children, in this tube). A design holds neither a
/// body tube nor a transition in a body tube (BodyTube::isCompatible() refuses them): those two
/// branches are Java's, kept.
///
/// A child of a kind Java has no test for, which in a design is a rail button, makes no part;
/// Java leaves it out without a word, and here the export gives the warning
/// RockSimExportContext::componentLeftOut() (the defect is named in RockSimExportContext.h).
/// Before a child's part is made the context is asked for the warning of an override that
/// covers the child's subcomponents (RockSimExportContext::warnOfSubcomponentOverride()).
///
/// A pod set and a parallel stage are attached as one pod for each of their instances
/// (PodSetDto::generatePodSetDtos(), ParallelStageDto::generateParallelStageDtos()), in the
/// instances' order.
///
/// Making the data transfer object may change the component it is made from (a tube coupler
/// places its children absolutely; a pod set and a parallel stage are split into their
/// instances), which is why the constructor takes it without const: RockSimSaver exports a copy
/// of the design's rocket.
class BodyTubeDto : public BasePartDto, public AttachableParts
{
public:
    /// Copy constructor: the fields of @p theORBodyTube and the parts of its children, which get
    /// the serial numbers after its own.
    BodyTubeDto(BodyTube& theORBodyTube, RockSimExportContext& context);

    /// Adds @p part to the end of the attached parts.
    void addAttachedPart(std::unique_ptr<BasePartDto> part) final;

    /// The attached parts, in their order.
    [[nodiscard]] const std::vector<std::unique_ptr<BasePartDto>>& getAttachedParts()
        const noexcept final
    {
        return m_attachedParts;
    }

protected:
    /// Copy constructor for the subclass of an inner tube (Java: BodyTubeDTO(InnerTube,
    /// RockSimExportContext), "used by subclasses"): the base part of @p theORInnerTube alone;
    /// the tube's own fields keep Java's defaults (0) and nothing is attached.
    BodyTubeDto(const InnerTube& theORInnerTube, RockSimExportContext& context);

    // Java's bean setters that the subclass of an inner tube calls: the diameters and the
    // overhang in mm, the flags as Java's setMotorMount(boolean) and setInsideTube(boolean).
    void setOD(double theOd) noexcept { m_od = theOd; }
    void setID(double theId) noexcept { m_id = theId; }
    void setMotorMount(bool motorMount) noexcept { m_isMotorMount = motorMount ? 1 : 0; }
    void setMotorDia(double theMotorDia) noexcept { m_motorDia = theMotorDia; }
    void setEngineOverhang(double theEngineOverhang) noexcept
    {
        m_engineOverhang = theEngineOverhang;
    }
    void setInsideTube(bool inside) noexcept { m_isInsideTube = inside ? 1 : 0; }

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

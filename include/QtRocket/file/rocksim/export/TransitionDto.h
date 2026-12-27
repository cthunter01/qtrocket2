#pragma once

#include <string_view>

#include "QtRocket/file/rocksim/export/AbstractTransitionDto.h"

namespace QtRocket
{

class RockSimExportContext;
class RockSimXmlWriter;
class Transition;

/// The RockSim XML element of a transition, <Transition> (OpenRocket's
/// file/rocksim/export/TransitionDTO): after the transition's common fields, FrontShoulderLen,
/// RearShoulderLen, FrontShoulderDia, RearShoulderDia, FrontDia and RearDia, in mm, from the
/// transition's fore and aft radii and shoulders.
///
/// A flipped nose cone (a tail cone) is written as one too (StageDto): its fore and aft values
/// are those the flipped component gives, the tip aft.
///
/// Differences from Java: the constructor takes the export's context, which gives the serial
/// number (BasePartDto); Java's constructors without one and the bean accessors, which nothing
/// uses, are not ported.
class TransitionDto final : public AbstractTransitionDto
{
public:
    /// Copy constructor: this instance is as equivalent as possible to @p theORTransition once
    /// the constructor returns.
    TransitionDto(Transition& theORTransition, RockSimExportContext& context);

protected:
    /// "Transition".
    [[nodiscard]] std::string_view elementName() const noexcept override;

    /// The transition's common fields, then the six of this class.
    void writeFields(RockSimXmlWriter& writer) const override;

private:
    double m_frontShoulderLen{0.0};
    double m_rearShoulderLen{0.0};
    double m_frontShoulderDia{0.0};
    double m_rearShoulderDia{0.0};
    double m_frontDia{0.0};
    double m_rearDia{0.0};
};

}  // namespace QtRocket

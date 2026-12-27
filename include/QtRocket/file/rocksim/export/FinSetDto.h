#pragma once

#include <string_view>

#include "QtRocket/file/rocksim/export/BasePartDto.h"

namespace QtRocket
{

class FinSet;
class RockSimExportContext;
class RockSimXmlWriter;

/// This class models XML elements for RockSim finsets (OpenRocket's
/// file/rocksim/export/FinSetDTO): the element <FinSet> of a trapezoidal or an elliptical fin
/// set, and the base of a freeform one's (CustomFinSetDto). After the base part's fields, in
/// JAXB's order: FinCount, RootChord, TipChord, SemiSpan, SweepDistance, Thickness, ShapeCode,
/// TipShapeCode, TabLength, TabDepth, TabOffset, SweepMode and CantAngle.
///
/// What the constructor takes from the fin set (FinSetDTO.java:61-88; lengths in mm):
/// - FinCount; CantAngle, getCantAngle() as it is (radians); Thickness; TabDepth, the tab's
///   height; TabLength; TabOffset, the tab's offset from the front of the fin
///   (getTabOffset(AxialMethod::TOP)); TipShapeCode (TipShapeCode::convertTipShapeCode() of the
///   cross-section); SweepMode, always 1.
/// - The base part's RadialAngle: getBaseRotation(), in radians.
/// - A TrapezoidFinSet: ShapeCode 0, RootChord getLength(), SemiSpan getHeight(), TipChord and
///   SweepDistance getSweep(). An EllipticalFinSet: ShapeCode 1, RootChord and SemiSpan. A
///   FreeformFinSet: ShapeCode 2; its outline is CustomFinSetDto's PointList.
/// The base part's Len of a fin set is 0.0 (BasePartDto).
///
/// Differences from Java: the constructor takes the export's context (BasePartDto); Java's
/// constructor without a component and the bean accessors are not ported.
class FinSetDto : public BasePartDto
{
public:
    /// Full copy constructor: the fin set of @p theORFinSet.
    FinSetDto(const FinSet& theORFinSet, RockSimExportContext& context);

protected:
    /// "FinSet".
    [[nodiscard]] std::string_view elementName() const noexcept override;

    /// The base part's fields, then the thirteen of a fin set.
    void writeFields(RockSimXmlWriter& writer) const override;

private:
    // Java's fields, in their order (JAXB's order of the elements).
    int    m_finCount;
    double m_rootChord{0.0};
    double m_tipChord{0.0};
    double m_semiSpan{0.0};
    double m_sweepDistance{0.0};
    double m_thickness;
    int    m_shapeCode{0};
    int    m_tipShapeCode;
    double m_tabLength;
    double m_tabDepth;
    double m_tabOffset;
    int    m_sweepMode{1};
    double m_cantAngle;
};

}  // namespace QtRocket

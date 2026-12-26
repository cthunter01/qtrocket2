#pragma once

#include <string>
#include <string_view>

#include "QtRocket/file/rocksim/export/FinSetDto.h"

namespace QtRocket
{

class FreeformFinSet;
class RockSimExportContext;
class RockSimXmlWriter;

/// The RockSim XML element of a freeform fin set, <CustomFinSet> (OpenRocket's
/// file/rocksim/export/CustomFinSetDTO): FinSetDto's fields, with ShapeCode 2, and after them
/// PointList, the fin's outline.
///
/// PointList (convertFreeFormPoints(), CustomFinSetDTO.java:37-47): the fin points
/// (getFinPoints()) in reverse order, from the last to the first, as RockSim has them, each as
/// its x in mm, a comma, its y in mm and a bar: "70.0,0.0|50.0,45.0|20.0,40.0|0.0,0.0|". The
/// numbers are written as Java's StringBuilder.append(double) writes them, Double.toString()
/// (Strings::javaDoubleToString()).
///
/// Differences from Java: the constructor takes the export's context (BasePartDto); Java's
/// constructor without a component and the bean accessors are not ported.
class CustomFinSetDto final : public FinSetDto
{
public:
    /// Copy constructor of sorts: the fin set of the free form finset @p ec.
    CustomFinSetDto(const FreeformFinSet& ec, RockSimExportContext& context);

protected:
    /// "CustomFinSet".
    [[nodiscard]] std::string_view elementName() const noexcept override;

    /// The fin set's fields, then PointList.
    void writeFields(RockSimXmlWriter& writer) const override;

private:
    std::string m_pointList;
};

}  // namespace QtRocket

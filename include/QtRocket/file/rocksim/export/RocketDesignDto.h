#pragma once

#include <optional>
#include <string>
#include <utility>

#include "QtRocket/file/rocksim/export/StageDto.h"

namespace QtRocket
{

class RockSimXmlWriter;

/// The RockSim XML element of a rocket design container, <RocketDesign> (OpenRocket's
/// file/rocksim/export/RocketDesignDTO): "really nothing more than a bunch of boilerplate XML
/// that does not change, coupled with the stage DTOs that are part of the rocket design".
///
/// Its 30 elements, in Java's order: Name; StageCount; the view state RockSim keeps, constant
/// (DisplayFlags 7, ViewType 0, ViewStageCount 3, ViewTypeEdit 0, ViewStageCountEdit 3,
/// ZoomFactor 0.0, ZoomFactorEdit 0.0, the four ScrollPos 0, ThreeDFlags 0, ThreeDFlagsEdit 0);
/// LastSerialNumber; the stages' override masses Stage3Mass, Stage2Mass, Stage1Mass and CGs
/// Stage3CG, Stage2CGAlone, Stage1CGAlone, which StageDto sets; Stage321CG and Stage32CG, always
/// 0.0 (OpenRocket bug 183, RockSimSaver); CPCalcFlags 1 and CPSimFlags 1; UseKnownMass; and the
/// three stages, Stage3Parts (the top one), Stage2Parts and Stage1Parts, each written also when
/// it is empty.
///
/// Java's defaults (a design made by hand, RockSimDocumentDTOTest.testDTO): no name, which
/// writes no Name element; StageCount 1; LastSerialNumber -1; the masses and CGs 0.0;
/// UseKnownMass 0; three stages without a part.
///
/// write() writes the 30 elements alone: the element around them is RockSimDesignDto's.
///
/// Only the setters and getters something uses exist (Java's bean has a getter and a setter for
/// each field that is not final): there is no setter for Stage321CG and Stage32CG, which QtRocket
/// never sets, and the getters are those of the stage count and the stages, which RockSimSaver
/// reads to count what QtRocket's loader would make of the design.
class RocketDesignDto final
{
public:
    /// A design with Java's defaults.
    RocketDesignDto() = default;

    void setName(std::string theName) { m_name = std::move(theName); }
    void setStageCount(int theStageCount) noexcept { m_stageCount = theStageCount; }
    void setStage3(StageDto theStage3) { m_stage3 = std::move(theStage3); }
    void setStage2(StageDto theStage2) { m_stage2 = std::move(theStage2); }
    void setStage1(StageDto theStage1) { m_stage1 = std::move(theStage1); }
    void setUseKnownMass(int useKnownMass) noexcept { m_useKnownMass = useKnownMass; }
    void setStage3Mass(double stage3Mass) noexcept { m_stage3Mass = stage3Mass; }
    void setStage2Mass(double stage2Mass) noexcept { m_stage2Mass = stage2Mass; }
    void setStage1Mass(double stage1Mass) noexcept { m_stage1Mass = stage1Mass; }
    void setStage3CG(double stage3CG) noexcept { m_stage3CG = stage3CG; }
    void setStage2CGAlone(double stage2CGAlone) noexcept { m_stage2CGAlone = stage2CGAlone; }
    void setStage1CGAlone(double stage1CGAlone) noexcept { m_stage1CGAlone = stage1CGAlone; }
    void setLastSerialNumber(int lastSerialNumber) noexcept
    {
        m_lastSerialNumber = lastSerialNumber;
    }

    [[nodiscard]] int             getStageCount() const noexcept { return m_stageCount; }
    [[nodiscard]] const StageDto& getStage3() const noexcept { return m_stage3; }
    [[nodiscard]] const StageDto& getStage2() const noexcept { return m_stage2; }
    [[nodiscard]] const StageDto& getStage1() const noexcept { return m_stage1; }

    /// Writes the design's elements, in Java's order, into the element that is open.
    void write(RockSimXmlWriter& writer) const;

private:
    std::optional<std::string> m_name;
    int                        m_stageCount{1};
    int                        m_lastSerialNumber{-1};
    double                     m_stage3Mass{0.0};
    double                     m_stage2Mass{0.0};
    double                     m_stage1Mass{0.0};
    double                     m_stage3CG{0.0};
    double                     m_stage2CGAlone{0.0};
    double                     m_stage1CGAlone{0.0};
    int                        m_useKnownMass{0};
    StageDto                   m_stage3;
    StageDto                   m_stage2;
    StageDto                   m_stage1;
};

}  // namespace QtRocket

#include "QtRocket/file/rocksim/export/RocketDesignDto.h"

#include <string_view>

#include "QtRocket/file/rocksim/export/RockSimXmlWriter.h"
#include "QtRocket/file/rocksim/export/StageDto.h"

namespace QtRocket
{

namespace
{

// The elements of the design, which Java names with literals (RocketDesignDTO.java:16-76), as
// the import's RocketDesignHandler names the ones it reads.
constexpr std::string_view kName               = "Name";
constexpr std::string_view kStageCount         = "StageCount";
constexpr std::string_view kDisplayFlags       = "DisplayFlags";
constexpr std::string_view kViewType           = "ViewType";
constexpr std::string_view kViewStageCount     = "ViewStageCount";
constexpr std::string_view kViewTypeEdit       = "ViewTypeEdit";
constexpr std::string_view kViewStageCountEdit = "ViewStageCountEdit";
constexpr std::string_view kZoomFactor         = "ZoomFactor";
constexpr std::string_view kZoomFactorEdit     = "ZoomFactorEdit";
constexpr std::string_view kScrollPosX         = "ScrollPosX";
constexpr std::string_view kScrollPosY         = "ScrollPosY";
constexpr std::string_view kScrollPosXEdit     = "ScrollPosXEdit";
constexpr std::string_view kScrollPosYEdit     = "ScrollPosYEdit";
constexpr std::string_view kThreeDFlags        = "ThreeDFlags";
constexpr std::string_view kThreeDFlagsEdit    = "ThreeDFlagsEdit";
constexpr std::string_view kLastSerialNumber   = "LastSerialNumber";
constexpr std::string_view kStage3Mass         = "Stage3Mass";
constexpr std::string_view kStage2Mass         = "Stage2Mass";
constexpr std::string_view kStage1Mass         = "Stage1Mass";
constexpr std::string_view kStage3CG           = "Stage3CG";
constexpr std::string_view kStage2CGAlone      = "Stage2CGAlone";
constexpr std::string_view kStage1CGAlone      = "Stage1CGAlone";
constexpr std::string_view kStage321CG         = "Stage321CG";
constexpr std::string_view kStage32CG          = "Stage32CG";
constexpr std::string_view kCPCalcFlags        = "CPCalcFlags";
constexpr std::string_view kCPSimFlags         = "CPSimFlags";
constexpr std::string_view kUseKnownMass       = "UseKnownMass";
constexpr std::string_view kStage3Parts        = "Stage3Parts";
constexpr std::string_view kStage2Parts        = "Stage2Parts";
constexpr std::string_view kStage1Parts        = "Stage1Parts";

// The values of Java's final fields: the view state RockSim keeps in a design.
constexpr int    kDisplayFlagsValue       = 7;
constexpr int    kViewTypeValue           = 0;
constexpr int    kViewStageCountValue     = 3;
constexpr int    kViewTypeEditValue       = 0;
constexpr int    kViewStageCountEditValue = 3;
constexpr double kZoomFactorValue         = 0.0;
constexpr double kZoomFactorEditValue     = 0.0;
constexpr int    kScrollPosValue          = 0;
constexpr int    kThreeDFlagsValue        = 0;
constexpr int    kThreeDFlagsEditValue    = 0;
constexpr int    kCPCalcFlagsValue        = 1;
constexpr int    kCPSimFlagsValue         = 1;

// Stage321CG and Stage32CG, the CGs of the stages together: QtRocket never sets them (OpenRocket
// bug 183; RockSimSaver.cpp says why), so they keep Java's default.
constexpr double kStage321CGValue = 0.0;
constexpr double kStage32CGValue  = 0.0;

/// Writes the element @p name with the parts of @p stage; an empty element for a stage without a
/// part.
void writeStage(RockSimXmlWriter& writer, std::string_view name, const StageDto& stage)
{
    writer.startElement(name);
    stage.write(writer);
    writer.endElement();
}

}  // namespace

void RocketDesignDto::write(RockSimXmlWriter& writer) const
{
    // A null String is no element (JAXB).
    if (m_name.has_value())
    {
        writer.element(kName, std::string_view{*m_name});
    }
    writer.element(kStageCount, m_stageCount);
    writer.element(kDisplayFlags, kDisplayFlagsValue);
    writer.element(kViewType, kViewTypeValue);
    writer.element(kViewStageCount, kViewStageCountValue);
    writer.element(kViewTypeEdit, kViewTypeEditValue);
    writer.element(kViewStageCountEdit, kViewStageCountEditValue);
    writer.element(kZoomFactor, kZoomFactorValue);
    writer.element(kZoomFactorEdit, kZoomFactorEditValue);
    writer.element(kScrollPosX, kScrollPosValue);
    writer.element(kScrollPosY, kScrollPosValue);
    writer.element(kScrollPosXEdit, kScrollPosValue);
    writer.element(kScrollPosYEdit, kScrollPosValue);
    writer.element(kThreeDFlags, kThreeDFlagsValue);
    writer.element(kThreeDFlagsEdit, kThreeDFlagsEditValue);
    writer.element(kLastSerialNumber, m_lastSerialNumber);
    writer.element(kStage3Mass, m_stage3Mass);
    writer.element(kStage2Mass, m_stage2Mass);
    writer.element(kStage1Mass, m_stage1Mass);
    writer.element(kStage3CG, m_stage3CG);
    writer.element(kStage2CGAlone, m_stage2CGAlone);
    writer.element(kStage1CGAlone, m_stage1CGAlone);
    writer.element(kStage321CG, kStage321CGValue);
    writer.element(kStage32CG, kStage32CGValue);
    writer.element(kCPCalcFlags, kCPCalcFlagsValue);
    writer.element(kCPSimFlags, kCPSimFlagsValue);
    writer.element(kUseKnownMass, m_useKnownMass);
    writeStage(writer, kStage3Parts, m_stage3);
    writeStage(writer, kStage2Parts, m_stage2);
    writeStage(writer, kStage1Parts, m_stage1);
}

}  // namespace QtRocket

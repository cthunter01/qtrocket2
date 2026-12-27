#include "QtRocket/file/rocksim/export/BasePartDto.h"

#include <array>
#include <format>
#include <optional>
#include <string>
#include <string_view>

#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/rocksim/RockSimDensityType.h"
#include "QtRocket/file/rocksim/RockSimFinishCode.h"
#include "QtRocket/file/rocksim/RockSimLocationMode.h"
#include "QtRocket/file/rocksim/export/RockSimExportContext.h"
#include "QtRocket/file/rocksim/export/RockSimXmlWriter.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/rocket/Appearance.h"
#include "QtRocket/rocket/ExternalComponent.h"
#include "QtRocket/rocket/FinSet.h"
#include "QtRocket/rocket/InternalComponent.h"
#include "QtRocket/rocket/LaunchLug.h"
#include "QtRocket/rocket/MassObject.h"
#include "QtRocket/rocket/ParallelStage.h"
#include "QtRocket/rocket/PodSet.h"
#include "QtRocket/rocket/RailButton.h"
#include "QtRocket/rocket/RecoveryDevice.h"
#include "QtRocket/rocket/RingComponent.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/StructuralComponent.h"
#include "QtRocket/rocket/SymmetricComponent.h"
#include "QtRocket/rocket/TubeFinSet.h"
#include "QtRocket/rocket/position/AxialMethod.h"
#include "QtRocket/util/Color.h"

namespace QtRocket
{

namespace
{

/// UseSingleColor, which Java never changes (BasePartDTO.java:80-81).
constexpr int kUseSingleColor = 1;

/// The largest value of a colour's channel: an opacity is the alpha over it (Java: "/ 255.0").
constexpr double kOpaqueAlpha = 255.0;

/// Whether @p component is a T (Java: Class.isInstance()).
template <class T>
[[nodiscard]] bool isInstanceOf(const RocketComponent& component)
{
    return dynamic_cast<const T*>(&component) != nullptr;
}

/// A row of Java's DEFAULT_FIGURE_COLORS: the components it is for, and their colour.
struct DefaultFigureColor
{
    bool (*isInstance)(const RocketComponent&);
    Color color;
};

/// The line colour of a component that has none of its own, by its class; the first row that
/// matches decides (Java: DEFAULT_FIGURE_COLORS, a LinkedHashMap, BasePartDTO.java:93-106).
/// Java's BodyComponent is SymmetricComponent here, into which QtRocket folds it (its only
/// subclass in Java). The rows of MassObject and RecoveryDevice are never reached, as both are
/// InternalComponents: kept as Java has them.
constexpr std::array<DefaultFigureColor, 10> kDefaultFigureColors{{
    {.isInstance = &isInstanceOf<SymmetricComponent>, .color = Color{0, 0, 240}},
    {.isInstance = &isInstanceOf<TubeFinSet>, .color = Color{0, 0, 200}},
    {.isInstance = &isInstanceOf<FinSet>, .color = Color{0, 0, 200}},
    {.isInstance = &isInstanceOf<LaunchLug>, .color = Color{0, 0, 180}},
    {.isInstance = &isInstanceOf<RailButton>, .color = Color{0, 0, 180}},
    {.isInstance = &isInstanceOf<InternalComponent>, .color = Color{170, 0, 100}},
    {.isInstance = &isInstanceOf<MassObject>, .color = Color{0, 0, 0}},
    {.isInstance = &isInstanceOf<RecoveryDevice>, .color = Color{255, 0, 0}},
    {.isInstance = &isInstanceOf<PodSet>, .color = Color{160, 160, 215}},
    {.isInstance = &isInstanceOf<ParallelStage>, .color = Color{198, 163, 184}},
}};

/// Java: getDefaultFigureColor(), black for a component of no row.
[[nodiscard]] Color defaultFigureColorOf(const RocketComponent& component)
{
    for (const DefaultFigureColor& row : kDefaultFigureColors)
    {
        if (row.isInstance(component))
        {
            return row.color;
        }
    }
    return Color::black();
}

/// Java: formatRgb(), String.format(Locale.US, "rgb(%d,%d,%d)", ...).
[[nodiscard]] std::string formatRgb(const Color& color)
{
    return std::format("rgb({},{},{})", color.red(), color.green(), color.blue());
}

}  // namespace

BasePartDto::BasePartDto(RockSimExportContext& context) : m_serialNumber(context.nextSerialNumber())
{
}

BasePartDto::BasePartDto(const RocketComponent& ec, RockSimExportContext& context)
  : m_serialNumber(context.nextSerialNumber())
{
    convertMassAndPosition(ec);
    convertMaterial(ec);
    convertRadialPosition(ec);
    convertColors(ec);
}

void BasePartDto::convertMassAndPosition(const RocketComponent& ec)
{
    m_calcCG    = ec.getCG().x * RockSimCommonConstants::kRockSimToOpenRocketLength;
    m_calcMass  = ec.getComponentMass() * RockSimCommonConstants::kRockSimToOpenRocketMass;
    m_knownCG   = ec.getOverrideCGX() * RockSimCommonConstants::kRockSimToOpenRocketLength;
    m_knownMass = ec.getMass() * RockSimCommonConstants::kRockSimToOpenRocketMass;

    if (!isInstanceOf<FinSet>(ec))
    {
        m_len = ec.getLength() * RockSimCommonConstants::kRockSimToOpenRocketLength;
    }
    m_useKnownCG = ec.isCGOverridden() || ec.isMassOverridden() ? 1 : 0;
    m_name       = ec.getName();

    m_xb = ec.getAxialOffset() * RockSimCommonConstants::kRockSimToOpenRocketLength;

    const RocketComponent* const parent = ec.getParent();
    // When the relative position is BOTTOM, the position location of the bottom edge of the
    // component is + to the right of the bottom of the parent, and - to the left. But in
    // RockSim, it's + to the left and - to the right. (An offset of 0 is written "-0.0", as
    // Java's "-1 * offset" gives it.)
    if (ec.getAxialMethod() == AxialMethod::BOTTOM)
    {
        m_xb = (-1 * ec.getAxialOffset()) * RockSimCommonConstants::kRockSimToOpenRocketLength;
    }
    else if (ec.getAxialMethod() == AxialMethod::MIDDLE)
    {
        if (parent != nullptr)
        {
            m_xb = (ec.getAxialOffset() + ((parent->getLength() - ec.getLength()) / 2)) *
                   RockSimCommonConstants::kRockSimToOpenRocketLength;
        }
        else
        {
            // Detached components (e.g., clustered clones) keep a valid position; use it to map
            // MIDDLE to TOP.
            m_xb = ec.getPosition().x * RockSimCommonConstants::kRockSimToOpenRocketLength;
        }
    }
}

void BasePartDto::setPlacedMaterial(AxialMethod method, const Material& material,
                                    double densityFactor)
{
    m_locationMode                = rockSimLocationModeToCode(method);
    m_density                     = material.getDensity() * densityFactor;
    m_densityType                 = rockSimDensityTypeToCode(material.getType());
    std::string_view compMaterial = material.getName();
    if (compMaterial.starts_with(RockSimCommonConstants::kMaterialPrefix))
    {
        compMaterial.remove_prefix(RockSimCommonConstants::kMaterialPrefix.size());
    }
    m_material = compMaterial;
}

void BasePartDto::convertMaterial(const RocketComponent& ec)
{
    if (const auto* const external = dynamic_cast<const ExternalComponent*>(&ec))
    {
        setPlacedMaterial(external->getAxialMethod(), external->getMaterial(),
                          RockSimCommonConstants::kRockSimToOpenRocketBulkDensity);
        m_finishCode = rockSimFinishCodeToCode(external->getFinish());
    }
    else if (const auto* const structural = dynamic_cast<const StructuralComponent*>(&ec))
    {
        setPlacedMaterial(structural->getAxialMethod(), structural->getMaterial(),
                          RockSimCommonConstants::kRockSimToOpenRocketBulkDensity);
    }
    else if (const auto* const recovery = dynamic_cast<const RecoveryDevice*>(&ec))
    {
        setPlacedMaterial(recovery->getAxialMethod(), recovery->getMaterial(),
                          RockSimCommonConstants::kRockSimToOpenRocketSurfaceDensity);
    }
}

void BasePartDto::convertRadialPosition(const RocketComponent& ec)
{
    if (const auto* const rc = dynamic_cast<const RingComponent*>(&ec))
    {
        m_radialAngle = rc->getRadialDirection();
        m_radialLoc = rc->getRadialPosition() * RockSimCommonConstants::kRockSimToOpenRocketLength;
    }
}

void BasePartDto::convertColors(const RocketComponent& ec)
{
    // Java: getColor(), or getDefaultFigureColor(), which is never null.
    const Color figureColor = ec.getColor().has_value() ? *ec.getColor() : defaultFigureColorOf(ec);
    m_color                 = formatRgb(figureColor);

    const std::optional<Appearance>& appearance = ec.getAppearance();
    if (appearance.has_value())
    {
        const Color& appearanceColor = appearance->getPaint();
        m_diffuseColor               = formatRgb(appearanceColor);
        m_ambientColor               = formatRgb(appearanceColor);
        m_opacity                    = appearanceColor.alpha() / kOpaqueAlpha;
    }
    else
    {
        m_diffuseColor = formatRgb(figureColor);
        m_opacity      = figureColor.alpha() / kOpaqueAlpha;
    }
}

void BasePartDto::write(RockSimXmlWriter& writer) const
{
    writer.startElement(elementName());
    writeFields(writer);
    writer.endElement();
}

void BasePartDto::writeFields(RockSimXmlWriter& writer) const
{
    writer.element(RockSimCommonConstants::kKnownMass, m_knownMass);
    writer.element(RockSimCommonConstants::kDensity, m_density);
    writer.element(RockSimCommonConstants::kMaterial, std::string_view{m_material});
    writer.element(RockSimCommonConstants::kName, std::string_view{m_name});
    writer.element(RockSimCommonConstants::kKnownCg, m_knownCG);
    writer.element(RockSimCommonConstants::kUseKnownCg, m_useKnownCG);
    writer.element(RockSimCommonConstants::kXb, m_xb);
    writer.element(RockSimCommonConstants::kCalcMass, m_calcMass);
    writer.element(RockSimCommonConstants::kCalcCg, m_calcCG);
    writer.element(RockSimCommonConstants::kDensityType, m_densityType);
    writer.element(RockSimCommonConstants::kRadialLoc, m_radialLoc);
    writer.element(RockSimCommonConstants::kRadialAngle, m_radialAngle);
    writer.element(RockSimCommonConstants::kOpacity, m_opacity);
    // A null String is no element (JAXB).
    if (m_diffuseColor.has_value())
    {
        writer.element(RockSimCommonConstants::kDiffuseColor, std::string_view{*m_diffuseColor});
    }
    if (m_ambientColor.has_value())
    {
        writer.element(RockSimCommonConstants::kAmbientColor, std::string_view{*m_ambientColor});
    }
    writer.element(RockSimCommonConstants::kUseSingleColor, kUseSingleColor);
    writer.element(RockSimCommonConstants::kLocationMode, m_locationMode);
    writer.element(RockSimCommonConstants::kLen, m_len);
    writer.element(RockSimCommonConstants::kFinishCode, m_finishCode);
    writer.element(RockSimCommonConstants::kSerialNumber, m_serialNumber);
    if (m_color.has_value())
    {
        writer.element(RockSimCommonConstants::kColor, std::string_view{*m_color});
    }
}

}  // namespace QtRocket

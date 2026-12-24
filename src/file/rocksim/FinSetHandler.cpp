#include "QtRocket/file/rocksim/FinSetHandler.h"

#include <algorithm>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "QtRocket/file/DocumentLoadingContext.h"
#include "QtRocket/file/TipShapeCode.h"
#include "QtRocket/file/openrocket/ComponentHandler.h"
#include "QtRocket/file/openrocket/LoaderWarnings.h"
#include "QtRocket/file/rocksim/BaseHandler.h"
#include "QtRocket/file/rocksim/RockSimAppearanceBuilder.h"
#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/rocksim/RockSimFinishCode.h"
#include "QtRocket/file/rocksim/RockSimLocationMode.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/file/simplesax/PlainTextHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/rocket/EllipticalFinSet.h"
#include "QtRocket/rocket/FinSet.h"
#include "QtRocket/rocket/Finish.h"
#include "QtRocket/rocket/FreeformFinSet.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/Transition.h"
#include "QtRocket/rocket/TrapezoidFinSet.h"
#include "QtRocket/rocket/position/AxialMethod.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/MathUtil.h"
#include "QtRocket/util/Strings.h"

namespace QtRocket
{

namespace
{

using Constants = RockSimCommonConstants;

/// The .ork loader's warning for a fin outline without a point (OpenRocket's FinSetPointHandler),
/// which the import gives for a point list without one (OpenRocket bug 175).
constexpr std::string_view kIllegalFinPoints = "Illegal fin points specification, ignoring.";

/// A new fin set of the class @p C as Java's constructor makes it: with the default materials
/// the context's preferences name (ComponentHandler::applyDefaultMaterials()).
template <class C>
[[nodiscard]] std::unique_ptr<C> newFinSet(const DocumentLoadingContext& context)
{
    auto finSet = std::make_unique<C>();
    ComponentHandler::applyDefaultMaterials(*finSet, context);
    return finSet;
}

/// The point of the parts @p aPoint of one pair of a point list, or nullopt with Java's warning
/// in @p warnings (FinSetHandler.java:395-416).
[[nodiscard]] std::optional<Coordinate> finPointOf(const std::vector<std::string>& aPoint,
                                                   WarningSet&                     warnings)
{
    if (aPoint.size() <= 1)
    {
        warnings.add("Invalid fin point pair.");
        return std::nullopt;
    }
    const Result<double> x = BaseHandler::parseDouble(aPoint.at(0));
    const Result<double> y = BaseHandler::parseDouble(aPoint.at(1));
    if (!x || !y)
    {
        warnings.add("Fin point not in numeric format.");
        return std::nullopt;
    }
    return Coordinate(*x / static_cast<double>(Constants::kRockSimToOpenRocketLength),
                      *y / static_cast<double>(Constants::kRockSimToOpenRocketLength));
}

/// Whether @p c is the point (0, 0).
[[nodiscard]] bool isOrigin(const Coordinate& c) noexcept
{
    return c.x == 0 && c.y == 0;
}

}  // namespace

FinSetHandler::FinSetHandler(const DocumentLoadingContext& context, RocketComponent& c)
  : m_context(&context), m_component(&c), m_appearanceBuilder(context)
{
}

Result<ElementHandler*> FinSetHandler::openElement(std::string_view /*element*/,
                                                   const Attributes& /*attributes*/,
                                                   WarningSet& /*warnings*/)
{
    return &PlainTextHandler::instance();
}

Result<void> FinSetHandler::closeElement(std::string_view element, const Attributes& /*attributes*/,
                                         std::string_view content, WarningSet& warnings)
{
    if (!closeFinSetElement(element, content))
    {
        // Java: the NumberFormatException, which skips the appearance builder too.
        warnings.add(BaseHandler::couldNotConvert(element, content));
        return {};
    }
    m_appearanceBuilder.processElement(element, content, warnings);
    return {};
}

bool FinSetHandler::closeFinSetElement(std::string_view element, std::string_view content)
{
    if (element == Constants::kName)
    {
        m_name = std::string(content);
    }
    if (element == Constants::kMaterial)
    {
        m_materialName = content;
    }
    if (element == Constants::kFinishCode)
    {
        return BaseHandler::readInt(content, [this](int code) {
            m_finish = QtRocket::asOpenRocket(rockSimFinishCodeFromCode(code));
        });
    }
    if (element == Constants::kXb || element == Constants::kLocationMode)
    {
        return closeLocationElement(element, content);
    }
    if (element == Constants::kFinCount)
    {
        return BaseHandler::readInt(content, [this](int count) { m_finCount = count; });
    }
    if (element == Constants::kTipShapeCode)
    {
        return BaseHandler::readInt(content, [this](int code) { m_tipShapeCode = code; });
    }
    if (element == Constants::kRadialAngle)
    {
        return BaseHandler::readDouble(content, [this](double angle) { m_radialAngle = angle; });
    }
    if (element == Constants::kShapeCode)
    {
        return BaseHandler::readInt(content, [this](int code) { m_shapeCode = code; });
    }
    if (element == Constants::kPointList)
    {
        m_pointList = std::string(content);
    }
    if (element == Constants::kUseKnownCg)
    {
        m_override = content == "1";
    }
    return closeDimensionElement(element, content) && closeMassElement(element, content);
}

bool FinSetHandler::closeLocationElement(std::string_view element, std::string_view content)
{
    if (element == Constants::kXb)
    {
        return BaseHandler::readDouble(
            content, Constants::kRockSimToOpenRocketLength, [this](double location) {
                m_location = location;

                // Account for the different relative distance directions used
                // Issue Ref: https://github.com/openrocket/openrocket/issues/881
                if (m_axialMethod.has_value() && *m_axialMethod == AxialMethod::BOTTOM)
                {
                    m_location = -m_location;
                }

                m_locationLoaded = true;
            });
    }
    return BaseHandler::readInt(content, [this](int code) {
        m_axialMethod = QtRocket::asOpenRocket(rockSimLocationModeFromCode(code));

        // If the location is loaded before the axialMethod, we still need to correct for the
        // different relative distance directions
        if (m_locationLoaded && *m_axialMethod == AxialMethod::BOTTOM)
        {
            m_location = -m_location;
        }
    });
}

bool FinSetHandler::closeDimensionElement(std::string_view element, std::string_view content)
{
    constexpr int kLength = Constants::kRockSimToOpenRocketLength;
    if (element == Constants::kRootChord)
    {
        return BaseHandler::readDouble(content, kLength, [this](double v) { m_rootChord = v; });
    }
    if (element == Constants::kTipChord)
    {
        return BaseHandler::readDouble(content, kLength, [this](double v) { m_tipChord = v; });
    }
    if (element == Constants::kSemiSpan)
    {
        return BaseHandler::readDouble(content, kLength, [this](double v) { m_semiSpan = v; });
    }
    if (element == "MidChordLen")
    {
        return BaseHandler::readDouble(content, kLength, [this](double v) { m_midChordLen = v; });
    }
    if (element == Constants::kSweepDistance)
    {
        return BaseHandler::readDouble(content, kLength, [this](double v) { m_sweepDistance = v; });
    }
    if (element == Constants::kThickness)
    {
        return BaseHandler::readDouble(content, kLength, [this](double v) { m_thickness = v; });
    }
    if (element == Constants::kTabLength)
    {
        return BaseHandler::readDouble(content, kLength, [this](double v) { m_tabLength = v; });
    }
    if (element == Constants::kTabDepth)
    {
        return BaseHandler::readDouble(content, kLength, [this](double v) { m_tabDepth = v; });
    }
    if (element == Constants::kTabOffset)
    {
        return BaseHandler::readDouble(content, kLength, [this](double v) { m_tabOffset = v; });
    }
    return true;
}

bool FinSetHandler::closeMassElement(std::string_view element, std::string_view content)
{
    if (element == Constants::kKnownMass)
    {
        return BaseHandler::readNonNegative(content, Constants::kRockSimToOpenRocketMass,
                                            [this](double v) { m_mass = v; });
    }
    if (element == Constants::kDensity)
    {
        return BaseHandler::readNonNegative(content, Constants::kRockSimToOpenRocketBulkDensity,
                                            [this](double v) { m_density = v; });
    }
    if (element == Constants::kKnownCg)
    {
        // Java divides the CG, a length, by the conversion of a mass, which is the same 1000.
        return BaseHandler::readNonNegative(content, Constants::kRockSimToOpenRocketMass,
                                            [this](double v) { m_cg = v; });
    }
    if (element == Constants::kCalcMass)
    {
        return BaseHandler::readDouble(content, Constants::kRockSimToOpenRocketMass,
                                       [this](double v) { m_calcMass = v; });
    }
    if (element == Constants::kCalcCg)
    {
        return BaseHandler::readDouble(content, Constants::kRockSimToOpenRocketLength,
                                       [this](double v) { m_calcCg = v; });
    }
    return true;
}

Result<void> FinSetHandler::endHandler(std::string_view /*element*/,
                                       const Attributes& /*attributes*/,
                                       std::string_view /*content*/, WarningSet& warnings)
{
    // Create the fin set and correct for overrides and actual material densities
    std::unique_ptr<FinSet> finSet = asOpenRocket(warnings);
    if (finSet == nullptr)
    {
        // OpenRocket bug 173: Java goes on with the null fin set of an unknown shape code and
        // dies of a NullPointerException, so that the design does not open.
        warnings.add(LoaderWarnings::rockSimUnknownFinShape(m_shapeCode));
        return {};
    }

    if (dynamic_cast<const Transition*>(m_component) != nullptr && m_shapeCode == 0)
    {
        // The fin set is in no tree: the new one is the result's, and the trapezoidal one ours.
        FreeformFinSet::ConversionResult converted = FreeformFinSet::convertFinSet(*finSet);
        // Java's `new FreeformFinSet()` takes the default materials the preferences name; its
        // material is the trapezoidal fin set's (copyFrom()), and the material of <Material>
        // replaces it below, so only its fillets keep the default.
        ComponentHandler::applyDefaultMaterials(*converted.detached, *m_context);
        finSet = std::move(converted.detached);
    }

    finSet->setAppearance(m_appearanceBuilder.getAppearance());

    if (m_component->isCompatible(*finSet))
    {
        BaseHandler::setOverride(*finSet, m_override, m_mass, m_cg);
        if (!m_override && finSet->getCrossSection() == FinCrossSection::AIRFOIL)
        {
            // Override mass anyway. This is done only for AIRFOIL because Rocksim does not
            // compute different mass/cg for different cross sections, but OpenRocket does. This
            // can lead to drastic differences in mass. To counteract that, the cross section
            // value is retained but the mass/cg is overridden with the calculated values from
            // Rocksim. This will best approximate the Rocksim design in OpenRocket.
            BaseHandler::setOverride(*finSet, true, m_calcMass, m_calcCg);
        }
        BaseHandler::updateComponentMaterial(*finSet, m_materialName, Material::Type::BULK,
                                             m_density, *m_context);
        // Not OpenRocket's: the .ork loader's bounds.
        if (BaseHandler::fitsLoaderBounds(*m_component, *finSet, warnings))
        {
            m_component->addChild(std::move(finSet));
        }
    }
    else
    {
        warnings.add(std::format("{} can not be attached to {}, ignoring component.",
                                 finSet->getComponentName(), m_component->getComponentName()));
    }
    return {};
}

std::unique_ptr<FinSet> FinSetHandler::asOpenRocket(WarningSet& warnings) const
{
    std::unique_ptr<FinSet> result;

    if (m_shapeCode == 0)
    {
        // Trapezoidal
        auto trapezoid = newFinSet<TrapezoidFinSet>(*m_context);
        trapezoid->setFinShape(m_rootChord, m_tipChord, m_sweepDistance, m_semiSpan, m_thickness);
        result = std::move(trapezoid);
    }
    else if (m_shapeCode == 1)
    {
        // Elliptical
        auto ellipse = newFinSet<EllipticalFinSet>(*m_context);
        ellipse->setHeight(m_semiSpan);
        ellipse->setLength(m_rootChord);
        result = std::move(ellipse);
    }
    else if (m_shapeCode == 2)
    {
        // Freeform
        auto                          freeform = newFinSet<FreeformFinSet>(*m_context);
        const std::vector<Coordinate> points   = toCoordinates(m_pointList, warnings);
        if (points.empty())
        {
            // OpenRocket bug 175: Java's setPoints() dies of an IndexOutOfBoundsException for no
            // point. The fin set keeps its default outline.
            warnings.add(kIllegalFinPoints);
        }
        else
        {
            freeform->setPoints(points);
        }
        result = std::move(freeform);
    }
    else
    {
        // OpenRocket bug 173: endHandler() ignores the fin set.
        return nullptr;
    }
    applyCommonValues(*result);
    return result;
}

void FinSetHandler::applyCommonValues(FinSet& finSet) const
{
    finSet.setThickness(m_thickness);
    // Java's setName(null) gives the component's name, as an empty name does.
    finSet.setName(m_name.value_or(std::string()));
    finSet.setFinCount(m_finCount);
    // OpenRocket bug 174: without a <LocationMode> Java sets a null axial method and dies of a
    // NullPointerException. The default of every other part, and of an unknown code.
    finSet.setAxialMethod(m_axialMethod.value_or(AxialMethod::TOP));
    finSet.setAxialOffset(m_location);
    finSet.setBaseRotation(m_radialAngle);
    finSet.setCrossSection(TipShapeCode::convertTipShapeCode(m_tipShapeCode));
    // OpenRocket bug 177: without a <FinishCode> Java sets a null finish, and the next save of
    // the design dies of a NullPointerException. The finish a new fin set has.
    finSet.setFinish(m_finish.value_or(Finish::NORMAL));
    finSet.setTabOffsetMethod(AxialMethod::TOP);
    finSet.setTabOffset(m_tabOffset);
    finSet.setTabLength(m_tabLength);
    // All TTW tabs in Rocksim are relative to the front of the fin, so set an offset if the
    // parent's fore radius is larger than the aft radius.
    const double radiusFront    = finSet.getParentFrontRadius(m_component).value_or(0.0);
    const double radiusTrailing = finSet.getParentTrailingRadius(m_component).value_or(0.0);
    const double tabDepthOffset = MathUtil::javaMax(radiusFront - radiusTrailing, 0.0);
    finSet.setTabHeight(m_tabDepth - tabDepthOffset);
}

std::vector<Coordinate> FinSetHandler::toCoordinates(std::optional<std::string_view> newPointList,
                                                     WarningSet&                     warnings)
{
    std::vector<Coordinate> result;
    if (newPointList.has_value() && !newPointList->empty())
    {
        for (const std::string& point : Strings::splitJava(*newPointList, '|'))
        {
            const std::optional<Coordinate> c =
                finPointOf(Strings::splitJava(point, ','), warnings);
            if (!c.has_value())
            {
                continue;
            }
            // RockSim sometimes saves a multitude of '0,0' coordinates, so ignore this
            if (result.empty() || !(isOrigin(result.back()) && isOrigin(*c)))
            {
                result.push_back(*c);
            }
        }
        // OpenRocket requires fin plan points be ordered from leading root chord to trailing root
        // chord in the Coordinate array.
        if (!result.empty() && isOrigin(result.back()))
        {
            std::ranges::reverse(result);
        }
    }
    return result;
}

}  // namespace QtRocket

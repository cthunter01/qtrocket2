#include "QtRocket/file/rocksim/BaseHandler.h"

#include <cmath>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "QtRocket/file/DocumentLoadingContext.h"
#include "QtRocket/file/openrocket/ComponentHandler.h"
#include "QtRocket/file/openrocket/DocumentConfig.h"
#include "QtRocket/file/openrocket/LoaderWarnings.h"
#include "QtRocket/file/rocksim/AttachedPartsHandler.h"
#include "QtRocket/file/rocksim/RockSimAppearanceBuilder.h"
#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/rocksim/RockSimDensityType.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/material/MaterialStorage.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/ExternalComponent.h"
#include "QtRocket/rocket/RecoveryDevice.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/ShockCord.h"
#include "QtRocket/rocket/StructuralComponent.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/MathUtil.h"
#include "QtRocket/util/Strings.h"

namespace QtRocket
{

namespace
{

/// Sets @p material on @p component through Java's public setMaterial(Material) of its class,
/// when it has one (BaseHandler.setMaterial(), by reflection: ExternalComponent,
/// StructuralComponent, RecoveryDevice, ShockCord). A material of a type the class does not
/// take is passed over: Java's setter throws, and the reflection swallows the
/// InvocationTargetException.
void setMaterial(RocketComponent& component, const Material& material)
{
    if (auto* const external = dynamic_cast<ExternalComponent*>(&component))
    {
        if (material.getType() == Material::Type::BULK)
        {
            external->setMaterial(material);
        }
        return;
    }
    if (auto* const structural = dynamic_cast<StructuralComponent*>(&component))
    {
        if (material.getType() == Material::Type::BULK)
        {
            structural->setMaterial(material);
        }
        return;
    }
    if (auto* const recovery = dynamic_cast<RecoveryDevice*>(&component))
    {
        if (material.getType() == Material::Type::SURFACE)
        {
            recovery->setMaterial(material);
        }
        return;
    }
    if (auto* const shockCord = dynamic_cast<ShockCord*>(&component);
        shockCord != nullptr && material.getType() == Material::Type::LINE)
    {
        shockCord->setMaterial(material);
    }
}

}  // namespace

BaseHandler::BaseHandler(const DocumentLoadingContext& context, int depth)
  : m_context(&context), m_depth(depth), m_appearanceBuilder(context)
{
}

Result<void> BaseHandler::closeElement(std::string_view element, const Attributes& /*attributes*/,
                                       std::string_view content, WarningSet& warnings)
{
    if (!closeCommonElement(getComponent(), element, content))
    {
        // Java: the NumberFormatException.
        warnings.add(couldNotConvert(element, content));
        return {};
    }
    m_appearanceBuilder.processElement(element, content, warnings);
    return {};
}

bool BaseHandler::closeCommonElement(RocketComponent& component, std::string_view element,
                                     std::string_view content)
{
    if (element == RockSimCommonConstants::kName)
    {
        component.setName(content);
    }
    if (element == RockSimCommonConstants::kKnownMass)
    {
        const Result<double> mass = parseDouble(content);
        if (!mass)
        {
            return false;
        }
        m_mass = MathUtil::javaMax(
            0.0, *mass / static_cast<double>(RockSimCommonConstants::kRockSimToOpenRocketMass));
    }
    if (element == RockSimCommonConstants::kDensity)
    {
        const Result<double> density = parseDouble(content);
        if (!density)
        {
            return false;
        }
        m_density = MathUtil::javaMax(0.0, *density);
    }
    if (element == RockSimCommonConstants::kKnownCg)
    {
        const Result<double> cg = parseDouble(content);
        if (!cg)
        {
            return false;
        }
        m_cg = MathUtil::javaMax(
            0.0, *cg / static_cast<double>(RockSimCommonConstants::kRockSimToOpenRocketLength));
    }
    if (element == RockSimCommonConstants::kUseKnownCg)
    {
        // Rocksim sets UseKnownCG to true to control the override of both cg and mass
        const bool override = content == "1";
        setOverride(component, override, m_mass, m_cg);
    }
    if (element == RockSimCommonConstants::kDensityType)
    {
        const Result<int> code = parseInt(content);
        if (!code)
        {
            return false;
        }
        m_densityType = rockSimDensityTypeFromCode(*code);
    }
    if (element == RockSimCommonConstants::kColor)
    {
        const std::string_view trimmed = Strings::trim(content);
        if (!trimmed.empty())
        {
            // OpenRocket bug 176: Java catches the NumberFormatException of a channel only, so
            // that a colour of fewer than three channels, an ArrayIndexOutOfBoundsException,
            // keeps the design from opening; and it stores a channel outside 0 to 255. Every
            // failure of parseColor() is a number that cannot be read here.
            const Result<Color> color = RockSimAppearanceBuilder::parseColor(trimmed);
            if (!color)
            {
                return false;
            }
            component.setColor(*color);
        }
    }
    return true;
}

Result<void> BaseHandler::endHandler(std::string_view /*element*/, const Attributes& /*attributes*/,
                                     std::string_view /*content*/, WarningSet& /*warnings*/)
{
    // Because of the order of XML elements in Rocksim, not all information is known at the time
    // it really needs to be acted upon. So we keep temporary instance variables to be used here
    // at the end of the parsing.
    m_density                  = computeDensity(m_densityType, m_density);
    RocketComponent& component = getComponent();

    // TODO - What RockSim components can have Appearances?
    if (isExternal(component.kind()))
    {
        // If a symmetric component is set to PreventSeam then it is repeated twice as many times
        // around the rocket.
        if (isBodyComponent(component.kind()) && m_appearanceBuilder.isPreventSeam())
        {
            m_appearanceBuilder.setScaleU(m_appearanceBuilder.getScaleU() * 2);
        }
        component.setAppearance(m_appearanceBuilder.getAppearance());
    }

    updateComponentMaterial(component, m_materialName, getMaterialType(), m_density, *m_context);
    return {};
}

double BaseHandler::computeDensity(RockSimDensityType type, double rawDensity)
{
    return rawDensity / asOpenRocket(type);
}

void BaseHandler::updateComponentMaterial(RocketComponent& component,
                                          std::string_view definedMaterial, Material::Type type,
                                          double density, const DocumentLoadingContext& context)
{
    // Java: `if (definedMaterial != null)`; the name is never null here.
    const Material custom = createCustomMaterial(type, definedMaterial, density, context);
    setMaterial(component, custom);
}

void BaseHandler::setOverride(RocketComponent& component, bool override, double mass, double cg)
{
    if (override)
    {
        component.setCGOverridden(override);
        component.setMassOverridden(override);
        // Rocksim does not support this type of override
        component.setSubcomponentsOverriddenMass(false);
        // Rocksim does not support this type of override
        component.setSubcomponentsOverriddenCG(false);
        component.setOverrideMass(mass);
        component.setOverrideCGX(cg);
    }
}

Material BaseHandler::createCustomMaterial(Material::Type type, std::string_view name,
                                           double density, const DocumentLoadingContext& context)
{
    if (const MaterialStorage* const application = context.getApplicationMaterials())
    {
        return application->findMaterial(type, name, density);
    }
    // An application without materials: nothing is found, so every material is the document's.
    const MaterialStorage none;
    return none.findMaterial(type, name, density);
}

bool BaseHandler::isCompatible(const RocketComponent& parent, ComponentKind child,
                               WarningSet& warnings, bool suppressWarnings)
{
    if (!parent.isCompatible(child))
    {
        if (!suppressWarnings)
        {
            warnings.add(std::format("{} can not be attached to {}, ignoring component.",
                                     DocumentConfig::javaClassName(child),
                                     parent.getComponentName()));
        }
        return false;
    }
    return true;
}

bool BaseHandler::fitsLoaderBounds(const RocketComponent& parent, const RocketComponent& child,
                                   WarningSet& warnings)
{
    if (!DocumentConfig::assemblyFits(parent, child))
    {
        warnings.add(LoaderWarnings::tooManyAssemblies(child.getComponentName()));
        return false;
    }
    if (!DocumentConfig::componentFits(parent, child))
    {
        warnings.add(LoaderWarnings::tooManyComponents(child.getComponentName()));
        return false;
    }
    if (!DocumentConfig::childFits(parent, child))
    {
        warnings.add(LoaderWarnings::tooManyInstances(child.getComponentName()));
        return false;
    }
    return true;
}

Result<double> BaseHandler::parseDouble(std::string_view text)
{
    const Result<double> value = DocumentConfig::parseDouble(text);
    if (value && !std::isfinite(*value))
    {
        // Decision L3 of the .ork loader: refused as a text that is no number.
        return fail(ErrorCode::INVALID_ARGUMENT,
                    std::format("For input string: \"{}\"", Strings::trim(text)));
    }
    return value;
}

Result<int> BaseHandler::parseInt(std::string_view text)
{
    return DocumentConfig::parseInt(text);
}

std::string BaseHandler::couldNotConvert(std::string_view element, std::string_view content)
{
    return std::format("Could not convert {} value of {}.  It is expected to be a number.", element,
                       content);
}

bool BaseHandler::countWithinBound(int count, WarningSet& warnings)
{
    if (count > DocumentConfig::kMaxCount)
    {
        warnings.add(LoaderWarnings::countAboveBound(DocumentConfig::kMaxCount));
        return false;
    }
    return true;
}

bool BaseHandler::instanceCountFits(const RocketComponent& component, int count,
                                    WarningSet& warnings)
{
    if (!DocumentConfig::instanceCountFits(component, count))
    {
        warnings.add(LoaderWarnings::kCountBeyondInstances);
        return false;
    }
    return true;
}

void BaseHandler::completeNewComponent(RocketComponent& component) const
{
    ComponentHandler::applyDefaultMaterials(component, *m_context);
}

void BaseHandler::addToParent(RocketComponent& parent, std::unique_ptr<RocketComponent> child)
{
    parent.addChild(std::move(child));
}

bool BaseHandler::attachOrKeep(RocketComponent& parent, std::unique_ptr<RocketComponent> component,
                               WarningSet& warnings)
{
    if (attach(parent, component, warnings))
    {
        return true;
    }
    keep(std::move(component));
    return false;
}

std::unique_ptr<RocketComponent> BaseHandler::releaseKept(const RocketComponent& component)
{
    for (auto it = m_kept.begin(); it != m_kept.end(); ++it)
    {
        if (it->get() == &component)
        {
            std::unique_ptr<RocketComponent> released = std::move(*it);
            m_kept.erase(it);
            return released;
        }
    }
    return nullptr;
}

ElementHandler* BaseHandler::keepChildHandler(std::unique_ptr<ElementHandler> handler)
{
    m_childHandler = std::move(handler);
    return m_childHandler.get();
}

ElementHandler* BaseHandler::attachedPartsHandler(RocketComponent& component)
{
    return keepChildHandler(std::make_unique<AttachedPartsHandler>(*m_context, component, m_depth));
}

}  // namespace QtRocket

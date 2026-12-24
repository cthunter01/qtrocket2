#include "QtRocket/file/rocksim/TubeFinSetHandler.h"

#include <algorithm>
#include <memory>
#include <string_view>
#include <utility>

#include "QtRocket/file/rocksim/BaseHandler.h"
#include "QtRocket/file/rocksim/PositionDependentHandler.h"
#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/rocksim/RockSimFinishCode.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/file/simplesax/PlainTextHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/TubeFinSet.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

namespace
{

/// The most tubes a tube fin set keeps (TubeFinSet::setFinCount() clamps to 1 ... 8): the count
/// the .ork loader's fincount asks the instance bound about.
constexpr int kTubesKept = 8;

}  // namespace

TubeFinSetHandler::TubeFinSetHandler(const DocumentLoadingContext& context, RocketComponent& c,
                                     WarningSet& warnings, int depth)
  : PositionDependentHandler(context, depth)
{
    std::unique_ptr<TubeFinSet> tubeFin = newComponent<TubeFinSet>();
    m_tubeFin                           = tubeFin.get();
    attachOrKeep(c, std::move(tubeFin), warnings);
}

TubeFinSet& TubeFinSetHandler::getComponent()
{
    return *m_tubeFin;
}

Material::Type TubeFinSetHandler::getMaterialType() const
{
    return Material::Type::BULK;
}

Result<ElementHandler*> TubeFinSetHandler::openElement(std::string_view /*element*/,
                                                       const Attributes& /*attributes*/,
                                                       WarningSet& /*warnings*/)
{
    return &PlainTextHandler::instance();
}

Result<void> TubeFinSetHandler::closeElement(std::string_view element, const Attributes& attributes,
                                             std::string_view content, WarningSet& warnings)
{
    if (Result<void> closed =
            PositionDependentHandler::closeElement(element, attributes, content, warnings);
        !closed)
    {
        return closed;
    }
    if (!closeTubeFinSetElement(element, content, warnings))
    {
        // Java: the NumberFormatException.
        warnings.add(couldNotConvert(element, content));
    }
    return {};
}

bool TubeFinSetHandler::closeTubeFinSetElement(std::string_view element, std::string_view content,
                                               WarningSet& warnings)
{
    using Constants     = RockSimCommonConstants;
    TubeFinSet& tubeFin = *m_tubeFin;
    if (element == Constants::kOd)
    {
        return readNonNegative(content, Constants::kRockSimToOpenRocketRadius,
                               [&tubeFin](double radius) { tubeFin.setOuterRadius(radius); });
    }
    if (element == Constants::kId)
    {
        return readNonNegative(content, Constants::kRockSimToOpenRocketRadius,
                               [&tubeFin](double radius) { tubeFin.setInnerRadius(radius); });
    }
    if (element == Constants::kLen)
    {
        return readNonNegative(content, Constants::kRockSimToOpenRocketLength,
                               [&tubeFin](double length) { tubeFin.setLength(length); });
    }
    if (element == Constants::kMaterial)
    {
        setMaterialName(content);
    }
    if (element == Constants::kRadialAngle)
    {
        return readDouble(content,
                          [&tubeFin](double rotation) { tubeFin.setBaseRotation(rotation); });
    }
    if (element == Constants::kTubeCount)
    {
        return readInt(content, [this, &warnings](int count) { setTubeCount(count, warnings); });
    }
    if (element == Constants::kFinishCode)
    {
        return readInt(content, [&tubeFin](int code) {
            tubeFin.setFinish(asOpenRocket(rockSimFinishCodeFromCode(code)));
        });
    }
    return true;
}

void TubeFinSetHandler::setTubeCount(int count, WarningSet& warnings)
{
    // Not OpenRocket's: the .ork loader's bound on the instances of a rocket, asked for the count
    // the fin set keeps.
    if (instanceCountFits(*m_tubeFin, std::min(count, kTubesKept), warnings))
    {
        m_tubeFin->setFinCount(count);
    }
}

}  // namespace QtRocket

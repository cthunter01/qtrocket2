#include "QtRocket/file/svg/SvgRocketPartsExporter.h"

#include <algorithm>
#include <array>
#include <expected>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

#include "QtRocket/file/svg/FinSvgExporter.h"
#include "QtRocket/file/svg/ProfileSvgExporter.h"
#include "QtRocket/file/svg/RailButtonSvgExporter.h"
#include "QtRocket/file/svg/SvgBuilder.h"
#include "QtRocket/file/svg/SvgExportOptions.h"
#include "QtRocket/file/svg/TubeSvgExporter.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/Coaxial.h"
#include "QtRocket/rocket/ComponentAssembly.h"
#include "QtRocket/rocket/FinSet.h"
#include "QtRocket/rocket/LaunchLug.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/RailButton.h"
#include "QtRocket/rocket/RingComponent.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/SymmetricComponent.h"
#include "QtRocket/rocket/Transition.h"
#include "QtRocket/rocket/TubeFinSet.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/MathUtil.h"
#include "QtRocket/util/Strings.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket
{

namespace
{

using Part      = SvgRocketPartsExporter::Part;
using PartShape = SvgRocketPartsExporter::PartShape;

/// Millimetres per metre (Java's "/ 1000.0" of the label's size).
constexpr double kMillimetresPerMetre = 1000.0;

/// How collectRecursive() draws @p component, by Java's order of its instanceof tests; nullopt
/// for a component it draws nothing of.
[[nodiscard]] std::optional<PartShape> partShapeOf(const RocketComponent& component)
{
    if (dynamic_cast<const RingComponent*>(&component) != nullptr)
    {
        return PartShape::TUBE;
    }
    if (dynamic_cast<const FinSet*>(&component) != nullptr)
    {
        return PartShape::FIN_SET;
    }
    if (dynamic_cast<const NoseCone*>(&component) != nullptr)
    {
        return PartShape::PROFILE;
    }
    if (dynamic_cast<const BodyTube*>(&component) != nullptr ||
        dynamic_cast<const LaunchLug*>(&component) != nullptr ||
        dynamic_cast<const TubeFinSet*>(&component) != nullptr)
    {
        return PartShape::TUBE;
    }
    if (dynamic_cast<const Transition*>(&component) != nullptr)
    {
        return PartShape::PROFILE;
    }
    if (dynamic_cast<const RailButton*>(&component) != nullptr)
    {
        return PartShape::RAIL_BUTTON;
    }
    return std::nullopt;
}

/// Whether the export offers @p component (Java: collectExportableRecursive()'s instanceof
/// tests): a kind it draws, or an assembly.
[[nodiscard]] bool isOffered(const RocketComponent& component)
{
    return dynamic_cast<const FinSet*>(&component) != nullptr ||
           dynamic_cast<const BodyTube*>(&component) != nullptr ||
           dynamic_cast<const Transition*>(&component) != nullptr ||
           dynamic_cast<const RailButton*>(&component) != nullptr ||
           dynamic_cast<const LaunchLug*>(&component) != nullptr ||
           dynamic_cast<const TubeFinSet*>(&component) != nullptr ||
           dynamic_cast<const RingComponent*>(&component) != nullptr ||
           dynamic_cast<const ComponentAssembly*>(&component) != nullptr;
}

/// @p component as the class its part's shape draws (a programming error if it is not).
template <class T>
[[nodiscard]] const T& componentAs(const RocketComponent& component)
{
    const auto* const typed = dynamic_cast<const T*>(&component);
    QTROCKET_ASSERT(typed != nullptr);
    return *typed;
}

/// Java's Part.fromFinSet(): the fin's bounds; drawn moved by their smallest x and y.
[[nodiscard]] Part fromFinSet(const FinSet& finSet)
{
    const FinSvgExporter::Bounds bounds = FinSvgExporter::calculateBounds(finSet);
    return Part{.componentId = finSet.getId(),
                .shape       = PartShape::FIN_SET,
                .width       = bounds.getWidth(),
                .height      = bounds.getHeight(),
                .label       = finSet.getName(),
                .boundsMinX  = bounds.getMinX(),
                .boundsMinY  = bounds.getMinY()};
}

/// Java's Part.fromProfile(): the profile's width, twice its largest |y| high; drawn moved by its
/// smallest x (OpenRocket bug 188, see renderPart()).
[[nodiscard]] Part fromProfile(const SymmetricComponent& component)
{
    const ProfileSvgExporter::Bounds bounds = ProfileSvgExporter::calculateBounds(component);
    const double                     width  = bounds.getWidth();
    const double height = bounds.getMaxAbsY() * 2.0;  // accommodate top and bottom space
    return Part{.componentId = component.getId(),
                .shape       = PartShape::PROFILE,
                .width       = width,
                .height      = height,
                .label       = component.getName(),
                .boundsMinX  = bounds.getMinX()};
}

/// Java's Part.fromTube(): the two views of the tube for its length, which is read first.
[[nodiscard]] Part fromTube(const RocketComponent& component, const Coaxial& tube)
{
    const double                  length = component.getLength();
    const TubeSvgExporter::Bounds bounds = TubeSvgExporter::calculateBounds(tube, length);
    return Part{.componentId = component.getId(),
                .shape       = PartShape::TUBE,
                .width       = bounds.getWidth(),
                .height      = bounds.getHeight(),
                .label       = component.getName(),
                .length      = length};
}

/// Java's Part.fromRailButton(): the button's bounds; drawn moved by their smallest x and y.
[[nodiscard]] Part fromRailButton(const RailButton& railButton)
{
    const RailButtonSvgExporter::Bounds bounds = RailButtonSvgExporter::calculateBounds(railButton);
    return Part{.componentId = railButton.getId(),
                .shape       = PartShape::RAIL_BUTTON,
                .width       = bounds.getWidth(),
                .height      = bounds.getHeight(),
                .label       = railButton.getName(),
                .boundsMinX  = bounds.getMinX(),
                .boundsMinY  = bounds.getMinY()};
}

/// The part of @p component, drawn as @p shape (Java: collectRecursive()'s chain of factories).
[[nodiscard]] Part makePart(const RocketComponent& component, PartShape shape)
{
    switch (shape)
    {
        case PartShape::TUBE:
            return fromTube(component, componentAs<Coaxial>(component));
        case PartShape::FIN_SET:
            return fromFinSet(componentAs<FinSet>(component));
        case PartShape::PROFILE:
            return fromProfile(componentAs<SymmetricComponent>(component));
        case PartShape::RAIL_BUTTON:
            return fromRailButton(componentAs<RailButton>(component));
    }
    QTROCKET_UNREACHABLE();
}

/// Java's collectExportableRecursive(): @p component when it is offered, then its subtree.
void collectExportableRecursive(const RocketComponent& component, std::vector<Uuid>& components)
{
    if (isOffered(component))
    {
        components.push_back(component.getId());
    }
    for (const RocketComponent* const child : component.getChildren())
    {
        collectExportableRecursive(*child, components);
    }
}

/// Java's collectRecursive(): the part of @p component, unless it was processed, and then those of
/// its subtree; nothing for no component.
void collectRecursive(const RocketComponent* component, std::vector<Part>& parts,
                      std::unordered_set<Uuid>& processed)
{
    if (component == nullptr)
    {
        return;
    }

    // Skip if already processed to avoid duplicates; mark as processed before adding to parts
    if (!processed.insert(component->getId()).second)
    {
        return;
    }

    if (const std::optional<PartShape> shape = partShapeOf(*component))
    {
        parts.push_back(makePart(*component, *shape));
    }

    // Recursively process children (e.g., for ComponentAssembly)
    for (const RocketComponent* const child : component->getChildren())
    {
        collectRecursive(child, parts, processed);
    }
}

/// Java's calculateRowWidth(): the larger of 0.35 m and the largest width or height of a part
/// plus twice the padding and 0.05 m.
[[nodiscard]] double calculateRowWidth(std::span<const Part> parts)
{
    double maxDimension = 0;
    for (const Part& part : parts)
    {
        maxDimension = MathUtil::javaMax(maxDimension, MathUtil::javaMax(part.width, part.height));
    }
    return MathUtil::javaMax(SvgRocketPartsExporter::kDefaultRowWidth,
                             maxDimension + (2 * SvgRocketPartsExporter::kPartPadding) +
                                 SvgRocketPartsExporter::kRowWidthMargin);
}

/// Java's part.renderer.render(): draws @p part of @p component with its tile's corner plus the
/// padding at (@p originX, @p originY).
void renderPart(const Part& part, const RocketComponent& component, SvgBuilder& builder,
                double originX, double originY, const SvgExportOptions& options)
{
    switch (part.shape)
    {
        case PartShape::FIN_SET:
        {
            const double offsetX = originX - part.boundsMinX;
            const double offsetY = originY - part.boundsMinY;
            FinSvgExporter::drawFinSet(componentAs<FinSet>(component), builder, offsetX, offsetY,
                                       options);
            return;
        }
        case PartShape::PROFILE:
        {
            // center the full closed outline vertically within its tile
            const double midY = originY + (part.height / 2.0);
            // OpenRocket bug 188: Java draws at originX, so that a fore shoulder, which
            // ProfileSvgExporter draws from originX minus its length, reaches left out of the tile
            // (over the part before it) and the label is off the part's middle. Moved right by the
            // bounds' left edge, as a fin set and a rail button are, the profile fills its tile
            // (boundsMinX is 0 without a fore shoulder: the same x as Java's).
            const double profileX = originX - part.boundsMinX;
            ProfileSvgExporter::drawClosedProfile(componentAs<SymmetricComponent>(component),
                                                  builder, profileX, midY, options);
            return;
        }
        case PartShape::TUBE:
        {
            // Center the profiles vertically within the tile
            const double centerY = originY + (part.height / 2.0);
            TubeSvgExporter::drawTubeProfile(componentAs<Coaxial>(component), part.length, builder,
                                             originX, centerY, options);
            return;
        }
        case PartShape::RAIL_BUTTON:
        {
            // Rail button reference point is center bottom, so adjust originY to account for bounds
            const double adjustedY = originY - part.boundsMinY;
            const double adjustedX = originX - part.boundsMinX;
            RailButtonSvgExporter::drawRailButtonProfile(componentAs<RailButton>(component),
                                                         builder, adjustedX, adjustedY, options);
            return;
        }
    }
    QTROCKET_UNREACHABLE();
}

/// Java's layoutParts(): @p parts of @p root in rows of @p rowWidth, each with its label.
void layoutParts(SvgBuilder& builder, const RocketComponent& root, std::span<const Part> parts,
                 double rowWidth, const SvgExportOptions& options)
{
    double       cursorX   = 0;
    double       cursorY   = 0;
    double       rowHeight = 0;
    const double labelHeight =
        options.isShowLabels() ? (SvgRocketPartsExporter::kLabelFontSizeMm / kMillimetresPerMetre) +
                                     SvgRocketPartsExporter::kLabelSpacing
                               : 0;  // Convert mm to meters
    const double partSpacing = options.getPartSpacingM();

    for (const Part& part : parts)
    {
        const double width = part.width + (2 * SvgRocketPartsExporter::kPartPadding);
        const double height =
            part.height + (2 * SvgRocketPartsExporter::kPartPadding) + labelHeight;

        if (cursorX > 0 && cursorX + width + partSpacing > rowWidth)
        {
            cursorX = 0;
            cursorY += rowHeight + partSpacing;
            rowHeight = 0;
        }

        const double originX = cursorX + SvgRocketPartsExporter::kPartPadding;
        const double originY = cursorY + SvgRocketPartsExporter::kPartPadding;
        // The parts were collected from root, which nothing changed since (it is const).
        const RocketComponent* const component = root.findComponent(part.componentId);
        QTROCKET_ASSERT(component != nullptr);
        renderPart(part, *component, builder, originX, originY, options);

        // Add label below the part, centered horizontally
        if (options.isShowLabels() && !Strings::trim(part.label).empty())
        {
            const double labelX = originX + (part.width / 2.0);
            const double labelY = originY + part.height + SvgRocketPartsExporter::kLabelSpacing +
                                  (SvgRocketPartsExporter::kLabelFontSizeMm / kMillimetresPerMetre);
            builder.addText(labelX, labelY, part.label, SvgRocketPartsExporter::kLabelFontSizeMm,
                            options.getLabelColor());
        }

        // OpenRocket bug 189: Java adds the spacing only after a part that is not the first of its
        // row (cursorX += width + (cursorX > 0 ? partSpacing : 0)), so that the first two tiles of
        // every row touch. The spacing follows every part here; the test for a new row above is
        // Java's.
        cursorX += width + partSpacing;
        rowHeight = MathUtil::javaMax(rowHeight, height);
    }
}

}  // namespace

std::vector<Uuid> SvgRocketPartsExporter::collectExportableComponents(const RocketComponent& root)
{
    std::vector<Uuid> components;
    collectExportableRecursive(root, components);
    return components;
}

std::vector<SvgRocketPartsExporter::Part> SvgRocketPartsExporter::collectParts(
    const RocketComponent& root)
{
    std::vector<Part>        parts;
    std::unordered_set<Uuid> processed;
    collectRecursive(&root, parts, processed);
    return parts;
}

std::vector<SvgRocketPartsExporter::Part> SvgRocketPartsExporter::collectParts(
    const RocketComponent& root, std::span<const Uuid> componentIds)
{
    std::vector<Part>        parts;
    std::unordered_set<Uuid> processed;
    for (const Uuid& id : componentIds)
    {
        collectRecursive(root.findComponent(id), parts, processed);
    }
    return parts;
}

bool SvgRocketPartsExporter::exportsAnyPart(const RocketComponent& component)
{
    if (partShapeOf(component).has_value())
    {
        return true;
    }
    return std::ranges::any_of(component.getChildren(), [](const RocketComponent* const child) {
        return SvgRocketPartsExporter::exportsAnyPart(*child);
    });
}

Result<SvgBuilder> SvgRocketPartsExporter::buildSheet(const RocketComponent&  root,
                                                      std::span<const Uuid>   componentIds,
                                                      const SvgExportOptions& options)
{
    const std::vector<Part> parts = collectParts(root, componentIds);
    if (parts.empty())
    {
        return fail(ErrorCode::NOT_FOUND, std::string(kNoExportableComponents));
    }

    SvgBuilder   builder;
    const double rowWidth = calculateRowWidth(parts);

    layoutParts(builder, root, parts, rowWidth, options);

    return builder;
}

Result<std::string> SvgRocketPartsExporter::exportText(const RocketComponent&  root,
                                                       std::span<const Uuid>   componentIds,
                                                       const SvgExportOptions& options)
{
    Result<SvgBuilder> sheet = buildSheet(root, componentIds, options);
    if (!sheet)
    {
        return std::unexpected(std::move(sheet.error()));
    }
    return sheet->text();
}

Result<void> SvgRocketPartsExporter::exportTo(const RocketComponent&       root,
                                              std::span<const Uuid>        componentIds,
                                              const std::filesystem::path& destination,
                                              const SvgExportOptions&      options)
{
    Result<SvgBuilder> sheet = buildSheet(root, componentIds, options);
    if (!sheet)
    {
        return std::unexpected(std::move(sheet.error()));
    }
    return sheet->writeToFile(destination);
}

Result<void> SvgRocketPartsExporter::exportTo(const RocketComponent&       root,
                                              const std::filesystem::path& destination,
                                              const SvgExportOptions&      options)
{
    const std::array<Uuid, 1> rootId{root.getId()};
    return exportTo(root, rootId, destination, options);
}

}  // namespace QtRocket

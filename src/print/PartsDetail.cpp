#include "QtRocket/print/PartsDetail.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "QtRocket/material/Material.h"
#include "QtRocket/motor/Manufacturer.h"
#include "QtRocket/print/AbstractPrintStrategy.h"
#include "QtRocket/print/PageSize.h"
#include "QtRocket/print/PartsDetailIconSizes.h"
#include "QtRocket/print/PartsDetailTexts.h"
#include "QtRocket/print/ReportFlow.h"
#include "QtRocket/print/ReportParagraph.h"
#include "QtRocket/print/ReportTable.h"
#include "QtRocket/print/ReportTextMeasurer.h"
#include "QtRocket/print/ReportTextStyle.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/Bulkhead.h"
#include "QtRocket/rocket/ComponentAssembly.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/ExternalComponent.h"
#include "QtRocket/rocket/FinSet.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/rocket/LaunchLug.h"
#include "QtRocket/rocket/MassObject.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/Parachute.h"
#include "QtRocket/rocket/RadiusRingComponent.h"
#include "QtRocket/rocket/RingComponent.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/ShockCord.h"
#include "QtRocket/rocket/Streamer.h"
#include "QtRocket/rocket/Transition.h"
#include "QtRocket/rocket/preset/ComponentPreset.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

namespace
{

/// The grid's columns (TABLE_COLUMNS).
constexpr int kGridColumns = 7;

/// The bottom padding of the cells that stand in the middle of their row (the shock cord's, the
/// parachute's and the mass object's empty cells, and the mass object's name).
constexpr float kMiddlePaddingBottom = 12.0F;

/// The leadings of the phrases the cells are made of.
constexpr float kCellLeading      = 12.0F;
constexpr float kInnerLineLeading = 14.0F;

/// True for a length a page can have.
[[nodiscard]] bool isPageLength(float length) noexcept
{
    return std::isfinite(length) && length > 2.0F * ReportFlow::kMargin;
}

/// True when Java's String.trim() leaves nothing of @p text: no character above a blank.
[[nodiscard]] bool trimsToNothing(std::string_view text) noexcept
{
    return std::ranges::all_of(text, [](char c) { return static_cast<unsigned char>(c) <= 0x20; });
}

/// Adds a chunk to a phrase as iText's Phrase.add(Chunk) does: a chunk in the font of the one
/// before it becomes part of that one, unless one of the two is nothing but white space. So
/// "Length" and " 50 cm" are one text of the page, where "Dia", "out" and " 2 cm", whose fonts
/// differ, are three.
void addChunk(ReportParagraph& phrase, std::string text, const ReportTextStyle& style)
{
    if (!phrase.runs.empty() && phrase.runs.back().style == style &&
        !trimsToNothing(phrase.runs.back().text) && !trimsToNothing(text))
    {
        phrase.runs.back().text += text;
        return;
    }
    phrase.runs.push_back({.text = std::move(text), .style = style});
}

/// A phrase of the leading @p leading, without a chunk yet (new Phrase() and setLeading()).
[[nodiscard]] ReportParagraph phraseOf(float leading)
{
    ReportParagraph phrase;
    phrase.leading = leading;
    return phrase;
}

/// toLength(): @p length in the default length unit, with the unit.
[[nodiscard]] std::string toLength(double length)
{
    return unitGroup(UnitGroupId::LENGTH).getDefaultUnit().toStringUnit(length);
}

/// toMass(): @p mass in the default mass unit, with the unit.
[[nodiscard]] std::string toMass(double mass)
{
    return unitGroup(UnitGroupId::MASS).getDefaultUnit().toStringUnit(mass);
}

/// toMaterialDensity(): the density in the default unit of the material's type, in brackets
/// behind a blank.
[[nodiscard]] std::string toMaterialDensity(const Material& material)
{
    const Unit& unit = unitGroup(unitGroupId(material.getType())).getDefaultUnit();
    return std::format(" ({})", unit.toStringUnit(material.getDensity()));
}

/// ITextHelper.createCell(): a cell without content, with a bottom border.
[[nodiscard]] ReportCell emptyCell()
{
    ReportCell cell;
    cell.borderBottom = true;
    return cell;
}

/// ITextHelper.createCell(text, PdfPCell.BOTTOM): @p text in the normal style, with a bottom
/// border.
[[nodiscard]] ReportCell textCell(std::string text)
{
    ReportCell cell   = ReportCell::ofText(std::move(text), ReportTextStyle::normalStyle());
    cell.borderBottom = true;
    return cell;
}

/// The empty cell of a shock cord, a parachute and a mass object: ITextHelper.createCell() with
/// setVerticalAlignment(ALIGN_MIDDLE) and setPaddingBottom(12).
[[nodiscard]] ReportCell middleCell()
{
    ReportCell cell        = emptyCell();
    cell.verticalAlignment = ReportCell::VerticalAlignment::MIDDLE;
    cell.paddingBottom     = kMiddlePaddingBottom;
    return cell;
}

/// True for a stage: an AxialStage, a ParallelStage (a booster set) among them.
[[nodiscard]] bool isStage(const RocketComponent& component) noexcept
{
    return dynamic_cast<const AxialStage*>(&component) != nullptr;
}

/// The visitor: PartsDetailVisitorStrategy's goDeep(), handle(), close() and cell makers over a
/// ReportFlow.
class PartsDetailWriter
{
public:
    PartsDetailWriter(ReportFlow& flow, const std::set<int>& stages, const PartsDetailTexts& texts)
      : m_flow(&flow), m_stages(&stages), m_texts(&texts)
    {
    }

    /// goDeep(): @p components one level below what was visited so far. The stages are at
    /// level 1, their parts at level 2.
    void goDeep(const std::vector<const RocketComponent*>& components)
    {
        ++m_level;
        for (const RocketComponent* component : components)
        {
            handle(*component);
        }
        --m_level;
    }

    /// close(): the last grid.
    void close() { m_flow->add(m_grid); }

private:
    /// handle(): the line or the rows of @p component, by Java's chain of instanceof in its
    /// order, and its children where Java visits them.
    void handle(const RocketComponent& component)
    {
        // OpenRocket bug 232: The parts detail ignores the stage selection. A stage that is not
        // ticked prints neither its line nor its own parts; the ticked stages below it are printed.
        if (const auto* stage = dynamic_cast<const AxialStage*>(&component);
            stage != nullptr &&
            !AbstractPrintStrategy::shouldPrintStage(*m_stages, stage->getStageNumber()))
        {
            goToStagesBelow(component);
            return;
        }
        if (dynamic_cast<const ComponentAssembly*>(&component) != nullptr)
        {
            startAssembly(component);
            goDeep(component.getChildren());
            return;
        }
        if (handleExternal(component) || handleInternal(component))
        {
            return;
        }
        handleMassObject(component);
    }

    /// The stages below @p component, which is a stage that is not ticked or a part of one: every
    /// stage strapped to it, whatever carries it, goes to handle(), and nothing else is printed.
    /// The levels are counted as goDeep() counts them, so a stage has the indent it has in the
    /// report of every stage.
    void goToStagesBelow(const RocketComponent& component)
    {
        ++m_level;
        for (const RocketComponent* child : component.getChildren())
        {
            if (isStage(*child))
            {
                handle(*child);
            }
            else
            {
                goToStagesBelow(*child);
            }
        }
        --m_level;
    }

    /// An assembly's line (handle(), 157-171): the grid so far, a tab below level 1, the phrase
    /// and a new grid, which stays the current one after the assembly's own parts.
    void startAssembly(const RocketComponent& assembly)
    {
        // A grid without a row adds nothing and leaves the line open: two assemblies without a
        // part between them share a line (PartsDetail.h).
        close();
        if (m_level > 1)
        {
            m_flow->addTab(static_cast<float>(m_level - 1) * PartsDetail::kLevelIndent);
        }
        // ITextHelper.createPhrase(): a phrase of the default leading in the normal style.
        m_flow->addPhrase(ReportParagraph::ofText(
            std::format("{}: {}", m_texts->componentTypeName(assembly), assembly.getName()),
            ReportTextStyle::normalStyle(), ReportParagraph::kDefaultLeading));
        m_grid = ReportTable::ofColumns(kGridColumns);
    }

    /// The branches of the components on the rocket's outside (handle(), 172-245); false when
    /// @p component is none of them.
    [[nodiscard]] bool handleExternal(const RocketComponent& component)
    {
        if (const auto* lug = dynamic_cast<const LaunchLug*>(&component))
        {
            // No children are visited here.
            addRow(component, lug->getMaterial(),
                   outerInnerDiaCell(lug->getOuterRadius(), lug->getInnerRadius()));
            return true;
        }
        if (const auto* noseCone = dynamic_cast<const NoseCone*>(&component))
        {
            addRow(component, noseCone->getMaterial(),
                   textCell(m_texts->shapeName(noseCone->getShapeType())));
        }
        else if (const auto* transition = dynamic_cast<const Transition*>(&component))
        {
            addRow(component, transition->getMaterial(), transitionCell(*transition));
        }
        else if (const auto* bodyTube = dynamic_cast<const BodyTube*>(&component))
        {
            addRow(component, bodyTube->getMaterial(),
                   outerInnerDiaCell(bodyTube->getOuterRadius(), bodyTube->getInnerRadius()));
        }
        else if (const auto* finSet = dynamic_cast<const FinSet*>(&component))
        {
            addFinSetRow(*finSet);
        }
        // Java's next branch, a BodyComponent that is no body tube, transition or nose cone
        // (227-232), is never reached and not ported: OpenRocket has no other BodyComponent,
        // and QtRocket has no such class (SymmetricComponent holds what it had).
        else if (const auto* external = dynamic_cast<const ExternalComponent*>(&component))
        {
            // A rail button or a tube fin set (which is no FinSet): no fourth cell's text.
            addRow(component, external->getMaterial(), emptyCell());
        }
        else
        {
            return false;
        }
        goDeep(component.getChildren());
        return true;
    }

    /// The branches of the tubes and rings inside the rocket (handle(), 246-284); false when
    /// @p component is none of them.
    [[nodiscard]] bool handleInternal(const RocketComponent& component)
    {
        // An inner tube first, then the rings whose radii are set (a bulkhead and a centering
        // ring), then every other ring (a tube coupler, an engine block).
        if (const auto* innerTube = dynamic_cast<const InnerTube*>(&component))
        {
            addRow(component, innerTube->getMaterial(),
                   outerInnerDiaCell(innerTube->getOuterRadius(), innerTube->getInnerRadius()));
        }
        else if (const auto* radiusRing = dynamic_cast<const RadiusRingComponent*>(&component))
        {
            const bool bulkhead = dynamic_cast<const Bulkhead*>(&component) != nullptr;
            addRow(component, radiusRing->getMaterial(),
                   bulkhead ? diaCell(radiusRing->getOuterRadius() * 2)
                            : outerInnerDiaCell(radiusRing->getOuterRadius(),
                                                radiusRing->getInnerRadius()));
        }
        else if (const auto* ring = dynamic_cast<const RingComponent*>(&component))
        {
            addRow(component, ring->getMaterial(),
                   outerInnerDiaCell(ring->getOuterRadius(), ring->getInnerRadius()));
        }
        else
        {
            return false;
        }
        goDeep(component.getChildren());
        return true;
    }

    /// The branches of the mass objects (handle(), 285-361): none of them has children.
    void handleMassObject(const RocketComponent& component)
    {
        if (const auto* shockCord = dynamic_cast<const ShockCord*>(&component))
        {
            // The length is the cord's.
            addRow(component, shockCord->getMaterial(), middleCell(), shockCord->getCordLength());
        }
        else if (const auto* parachute = dynamic_cast<const Parachute*>(&component))
        {
            addParachuteRows(*parachute);
        }
        else if (const auto* streamer = dynamic_cast<const Streamer*>(&component))
        {
            addRow(component, streamer->getMaterial(), stripCell(*streamer));
        }
        // Java's next branch, a RecoveryDevice that is neither a parachute nor a streamer
        // (335-346), is never reached and not ported: OpenRocket has no other RecoveryDevice.
        else if (const auto* massObject = dynamic_cast<const MassObject*>(&component))
        {
            addMassObjectRow(*massObject);
        }
    }

    /// A part's row: the icon, the name, the material, @p fourth, the length and the mass.
    void addRow(const RocketComponent& component, const Material& material, ReportCell fourth)
    {
        addRow(component, material, std::move(fourth), component.getLength());
    }

    void addRow(const RocketComponent& component, const Material& material, ReportCell fourth,
                double length)
    {
        m_grid.addCell(iconCell(component.kind()));
        m_grid.addCell(nameCell(component.getName(), component.getPresetComponent()));
        m_grid.addCell(materialCell(material));
        m_grid.addCell(std::move(fourth));
        m_grid.addCell(lengthCell(length));
        m_grid.addCell(massCell(component.getMass()));
    }

    /// handleFins(): the name with the fin count and without a preset's line, the thickness and
    /// an empty cell where the other rows have the length.
    void addFinSetRow(const FinSet& finSet)
    {
        // OpenRocket's handleFins() draws the fin set (PrintableFinSet.createImage()), makes an
        // iText image of the drawing and adds it to a cell that it never adds to the grid: the
        // work of a template for nothing. Not ported; the cell that is added in its place is empty.
        m_grid.addCell(iconCell(finSet.kind()));
        m_grid.addCell(
            nameCell(std::format("{} ({})", finSet.getName(), finSet.getFinCount()), nullptr));
        m_grid.addCell(materialCell(finSet.getMaterial()));
        m_grid.addCell(textCell(m_texts->thick + toLength(finSet.getThickness())));
        m_grid.addCell(emptyCell());
        m_grid.addCell(massCell(finSet.getMass()));
    }

    /// A parachute's two rows (handle(), 297-322): the canopy with its diameter, and the shroud
    /// lines, without an icon, under the parachute's preset.
    void addParachuteRows(const Parachute& parachute)
    {
        addRow(parachute, parachute.getMaterial(), diaCell(parachute.getDiameter()));

        m_grid.addCell(iconCell(std::nullopt));
        m_grid.addCell(nameCell(m_texts->shroudLines, parachute.getPresetComponent()));
        m_grid.addCell(materialCell(parachute.getLineMaterial()));
        m_grid.addCell(textCell(m_texts->lines + std::format("{}", parachute.getLineCount())));
        m_grid.addCell(lengthCell(parachute.getLineLength()));
        m_grid.addCell(middleCell());
    }

    /// A mass component's row (handle(), 347-360): the name in the middle of the row, an empty
    /// cell in the material's place and in the length's (in Java one cell object added twice).
    void addMassObjectRow(const MassObject& massObject)
    {
        m_grid.addCell(iconCell(massObject.kind()));
        ReportCell name        = nameCell(massObject.getName(), massObject.getPresetComponent());
        name.verticalAlignment = ReportCell::VerticalAlignment::MIDDLE;
        name.paddingBottom     = kMiddlePaddingBottom;
        m_grid.addCell(std::move(name));
        m_grid.addCell(middleCell());
        m_grid.addCell(diaCell(massObject.getRadius() * 2));
        m_grid.addCell(middleCell());
        m_grid.addCell(massCell(massObject.getMass()));
    }

    /// iconToImage(): the large icon of a component of the kind @p kind at kIconScale of its
    /// pixel size in a cell of that height, centred; a cell without content for no component
    /// (the shroud lines) and for a kind without a large icon.
    [[nodiscard]] static ReportCell iconCell(std::optional<ComponentKind> kind)
    {
        ReportCell cell;
        if (kind.has_value())
        {
            if (const std::optional<PartsDetailIconSize> pixels = partsDetailIconSize(*kind))
            {
                const float width  = static_cast<float>(pixels->width) * PartsDetail::kIconScale;
                const float height = static_cast<float>(pixels->height) * PartsDetail::kIconScale;
                // new PdfPCell(image): no padding.
                cell             = ReportCell::ofBox(ReportBox::forIcon(*kind, width, height));
                cell.fixedHeight = height;
            }
        }
        cell.horizontalAlignment = ReportAlignment::CENTER;
        cell.verticalAlignment   = ReportCell::VerticalAlignment::MIDDLE;
        return cell;
    }

    /// createNameCell(): the name over two columns, each of its lines behind a tab at 10 points
    /// for each level below a stage's own parts, and the manufacturer and part number of
    /// @p preset below it, small.
    [[nodiscard]] ReportCell nameCell(std::string name, const ComponentPreset* preset) const
    {
        ReportParagraph paragraph = phraseOf(kCellLeading);
        // The parts are at level 2 or below: the tab's position is never below 0.
        paragraph.indent = static_cast<float>(std::max(m_level - 2, 0)) * PartsDetail::kLevelIndent;
        paragraph.runs.push_back(
            {.text = std::move(name), .style = ReportTextStyle::normalStyle()});
        if (preset != nullptr)
        {
            // Chunk.NEWLINE, the tab again and the small chunk.
            paragraph.runs.back().text += '\n';
            paragraph.runs.push_back(
                {.text  = std::format("{} {}", preset->getManufacturer().toString(),
                                      preset->getPartNo()),
                 .style = ReportTextStyle::smallStyle()});
        }
        ReportCell cell   = ReportCell::ofParagraph(std::move(paragraph));
        cell.colspan      = 2;
        cell.borderBottom = true;
        return cell;
    }

    /// createMaterialCell(): the name, and below it the density, small. Each is a chunk added
    /// to the cell, which makes it a paragraph of its font's leading (13.5 and 9); Java's
    /// setLeading(13, 0) on the cell has no effect on them and is not ported.
    [[nodiscard]] static ReportCell materialCell(const Material& material)
    {
        ReportCell cell = emptyCell();
        cell.paragraphs.push_back(
            ReportParagraph::ofText(material.getName(), ReportTextStyle::normalStyle()));
        cell.paragraphs.push_back(
            ReportParagraph::ofText(toMaterialDensity(material), ReportTextStyle::smallStyle()));
        return cell;
    }

    /// A diameter's line: "Dia", @p which small and the value behind @p blanks.
    [[nodiscard]] ReportParagraph diaLine(float leading, const std::string& which,
                                          std::string_view blanks, double diameter) const
    {
        ReportParagraph phrase = phraseOf(leading);
        addChunk(phrase, m_texts->diameter, ReportTextStyle::normalStyle());
        addChunk(phrase, which, ReportTextStyle::smallStyle());
        addChunk(phrase, std::format("{}{}", blanks, toLength(diameter)),
                 ReportTextStyle::normalStyle());
        return phrase;
    }

    /// createDiaCell(): the outer diameter alone.
    [[nodiscard]] ReportCell diaCell(double diameter) const
    {
        ReportCell cell = emptyCell();
        cell.paragraphs.push_back(diaLine(kCellLeading, m_texts->outer, " ", diameter));
        return cell;
    }

    /// createOuterInnerDiaCell(): the inner diameter's line, which createInnerDiaCell() adds
    /// first, and the outer one's below it.
    [[nodiscard]] ReportCell outerInnerDiaCell(double outerRadius, double innerRadius) const
    {
        ReportCell cell = emptyCell();
        cell.paragraphs.push_back(
            diaLine(kInnerLineLeading, m_texts->inner, "  ", innerRadius * 2));
        cell.paragraphs.push_back(diaLine(kCellLeading, m_texts->outer, " ", outerRadius * 2));
        return cell;
    }

    /// A transition's fourth cell (handle(), 199-206): the fore and the aft diameter, each a
    /// chunk added to the cell.
    [[nodiscard]] ReportCell transitionCell(const Transition& transition) const
    {
        ReportCell cell = emptyCell();
        cell.paragraphs.push_back(ReportParagraph::ofText(
            m_texts->foreDiameter + toLength(transition.getForeRadius() * 2),
            ReportTextStyle::normalStyle()));
        cell.paragraphs.push_back(
            ReportParagraph::ofText(m_texts->aftDiameter + toLength(transition.getAftRadius() * 2),
                                    ReportTextStyle::normalStyle()));
        return cell;
    }

    /// createStrip(): a streamer's strip, its length and below it its width.
    [[nodiscard]] ReportCell stripCell(const Streamer& streamer) const
    {
        const ReportTextStyle normal = ReportTextStyle::normalStyle();
        ReportCell            cell   = emptyCell();
        ReportParagraph       length = phraseOf(kCellLeading);
        addChunk(length, m_texts->length, normal);
        addChunk(length, " " + toLength(streamer.getStripLength()), normal);
        cell.paragraphs.push_back(std::move(length));
        ReportParagraph width = phraseOf(kInnerLineLeading);
        addChunk(width, m_texts->width, normal);
        addChunk(width, "  " + toLength(streamer.getStripWidth()), normal);
        cell.paragraphs.push_back(std::move(width));
        return cell;
    }

    /// createLengthCell() and createMassCell().
    [[nodiscard]] ReportCell lengthCell(double length) const
    {
        return textCell(m_texts->len + toLength(length));
    }

    [[nodiscard]] ReportCell massCell(double mass) const
    {
        return textCell(m_texts->mass + toMass(mass));
    }

    ReportFlow*             m_flow;
    const std::set<int>*    m_stages;
    const PartsDetailTexts* m_texts;
    /// The grid the rows go into: the last assembly's. (OpenRocket has none before the first
    /// assembly; the rocket's children are stages, so that no part comes before one, and a grid
    /// without a row adds nothing.)
    ReportTable m_grid{ReportTable::ofColumns(kGridColumns)};
    /// The level of the components that are being visited, from 1 for the stages.
    int m_level{0};
};

}  // namespace

Result<PartsDetail> PartsDetail::create(const Rocket& rocket, const std::set<int>& stages,
                                        const PageSize&           pageSize,
                                        const ReportTextMeasurer& measurer,
                                        const PartsDetailTexts&   texts)
{
    if (!isPageLength(pageSize.width) || !isPageLength(pageSize.height))
    {
        return fail(ErrorCode::INVALID_ARGUMENT,
                    std::format("The parts detail cannot be laid out on a page of {} by {} "
                                "points.",
                                pageSize.width, pageSize.height));
    }

    PartsDetail report;
    report.m_pageSize = pageSize;

    ReportFlow flow(pageSize, measurer);
    // The visitor's constructor: PrintUtilities.addText(doc, PrintUtilities.BIG_BOLD,
    // PARTS_DETAIL).
    flow.add(ReportParagraph::ofText(texts.partsDetail, ReportTextStyle::bigBoldStyle(),
                                     ReportParagraph::kDefaultLeading));
    PartsDetailWriter writer(flow, stages, texts);
    // writeToDocument() and close().
    writer.goDeep(rocket.getChildren());
    writer.close();

    // A line that is still open, an assembly's without a part below it, is on its page: what
    // PrintController's newPage() after the report makes of it.
    const auto pages = flow.pages();
    report.m_pages.assign(pages.begin(), pages.end());
    return report;
}

}  // namespace QtRocket

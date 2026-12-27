#include "QtRocket/print/PrintableKind.h"

#include <optional>
#include <string_view>
#include <vector>

namespace QtRocket
{

std::string_view printableKindName(PrintableKind kind) noexcept
{
    switch (kind)
    {
        case PrintableKind::DESIGN_REPORT:
            return "DESIGN_REPORT";
        case PrintableKind::MONTE_CARLO_REPORT:
            return "MONTE_CARLO_REPORT";
        case PrintableKind::PARTS_DETAIL:
            return "PARTS_DETAIL";
        case PrintableKind::NOSE_CONE_TEMPLATE:
            return "NOSE_CONE_TEMPLATE";
        case PrintableKind::TRANSITION_TEMPLATE:
            return "TRANSITION_TEMPLATE";
        case PrintableKind::CENTERING_RING_TEMPLATE:
            return "CENTERING_RING_TEMPLATE";
        case PrintableKind::FIN_TEMPLATE:
            return "FIN_TEMPLATE";
        case PrintableKind::FIN_MARKING_GUIDE:
            return "FIN_MARKING_GUIDE";
    }
    return "DESIGN_REPORT";  // not reached: the switch covers every kind
}

std::optional<PrintableKind> printableKindFromName(std::string_view name) noexcept
{
    for (const PrintableKind kind : kAllPrintableKinds)
    {
        if (printableKindName(kind) == name)
        {
            return kind;
        }
    }
    return std::nullopt;
}

std::string_view descriptionKey(PrintableKind kind) noexcept
{
    switch (kind)
    {
        case PrintableKind::DESIGN_REPORT:
            return "OpenRocketPrintable.DesignReport";
        case PrintableKind::MONTE_CARLO_REPORT:
            return "OpenRocketPrintable.MonteCarloReport";
        case PrintableKind::PARTS_DETAIL:
            return "OpenRocketPrintable.Partsdetail";
        case PrintableKind::NOSE_CONE_TEMPLATE:
            return "OpenRocketPrintable.Noseconetemplates";
        case PrintableKind::TRANSITION_TEMPLATE:
            return "OpenRocketPrintable.Transitiontemplates";
        case PrintableKind::CENTERING_RING_TEMPLATE:
            return "OpenRocketPrintable.Centeringringtemplates";
        case PrintableKind::FIN_TEMPLATE:
            return "OpenRocketPrintable.Fintemplates";
        case PrintableKind::FIN_MARKING_GUIDE:
            return "OpenRocketPrintable.Finmarkingguide";
    }
    return "OpenRocketPrintable.DesignReport";  // not reached
}

std::string_view englishDescription(PrintableKind kind) noexcept
{
    switch (kind)
    {
        case PrintableKind::DESIGN_REPORT:
            return "Design Report";
        case PrintableKind::MONTE_CARLO_REPORT:
            return "Monte Carlo analysis report";
        case PrintableKind::PARTS_DETAIL:
            return "Parts detail";
        case PrintableKind::NOSE_CONE_TEMPLATE:
            return "Nose Cone templates";
        case PrintableKind::TRANSITION_TEMPLATE:
            return "Transition templates";
        case PrintableKind::CENTERING_RING_TEMPLATE:
            return "Centering Ring templates";
        case PrintableKind::FIN_TEMPLATE:
            return "Fin templates";
        case PrintableKind::FIN_MARKING_GUIDE:
            return "Fin marking guide";
    }
    return "Design Report";  // not reached
}

bool isStageSpecific(PrintableKind kind) noexcept
{
    return kind == PrintableKind::PARTS_DETAIL || kind == PrintableKind::FIN_TEMPLATE;
}

bool isInitiallySelected(PrintableKind kind) noexcept
{
    return kind != PrintableKind::MONTE_CARLO_REPORT;
}

int printOrder(PrintableKind kind) noexcept
{
    switch (kind)
    {
        case PrintableKind::DESIGN_REPORT:
            return 1;
        case PrintableKind::MONTE_CARLO_REPORT:
            return 2;
        case PrintableKind::PARTS_DETAIL:
            return 3;
        case PrintableKind::NOSE_CONE_TEMPLATE:
            return 4;
        case PrintableKind::TRANSITION_TEMPLATE:
            return 5;
        case PrintableKind::CENTERING_RING_TEMPLATE:
            return 6;
        case PrintableKind::FIN_TEMPLATE:
            return 7;
        case PrintableKind::FIN_MARKING_GUIDE:
            return 8;
    }
    return 1;  // not reached
}

std::vector<PrintableKind> unstagedPrintableKinds()
{
    std::vector<PrintableKind> unstaged;
    for (const PrintableKind kind : kAllPrintableKinds)
    {
        if (!isStageSpecific(kind))
        {
            unstaged.push_back(kind);
        }
    }
    return unstaged;
}

}  // namespace QtRocket

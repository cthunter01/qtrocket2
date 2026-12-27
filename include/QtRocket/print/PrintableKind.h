#pragma once

#include <array>
#include <optional>
#include <string_view>
#include <vector>

namespace QtRocket
{

/// The kinds of thing Print design info prints (OpenRocket's Swing gui/print/OpenRocketPrintable),
/// in declaration order, which is the order they go into the PDF (PrintableContext keeps them in
/// a TreeMap keyed by the enum, and PrintController writes them in its order).
///
/// Java's enum carries the translation key of its description, whether it is stage specific and
/// a print order (1 to 8, the declaration order: unused for the order, which the TreeMap
/// decides); here those are free functions. Its getDescription() is the GUI's (tr() of
/// descriptionKey()), and so is findByDescription(), which the print dialog's check tree uses to
/// map a shown text back to its kind: QtRocket's tree keeps the kinds themselves.
enum class PrintableKind
{
    /// The design report: the figure, the header and the flight and motor table of each
    /// configuration.
    DESIGN_REPORT,
    /// The Monte Carlo analysis report.
    MONTE_CARLO_REPORT,
    /// The parts detail table (stage specific).
    PARTS_DETAIL,
    /// The nose cone templates.
    NOSE_CONE_TEMPLATE,
    /// The transition templates.
    TRANSITION_TEMPLATE,
    /// The centering ring templates.
    CENTERING_RING_TEMPLATE,
    /// The fin templates (stage specific).
    FIN_TEMPLATE,
    /// The fin marking guide.
    FIN_MARKING_GUIDE,
};

/// Every kind, in declaration order (OpenRocketPrintable.values()).
inline constexpr std::array<PrintableKind, 8> kAllPrintableKinds{
    PrintableKind::DESIGN_REPORT,       PrintableKind::MONTE_CARLO_REPORT,
    PrintableKind::PARTS_DETAIL,        PrintableKind::NOSE_CONE_TEMPLATE,
    PrintableKind::TRANSITION_TEMPLATE, PrintableKind::CENTERING_RING_TEMPLATE,
    PrintableKind::FIN_TEMPLATE,        PrintableKind::FIN_MARKING_GUIDE};

/// Java's Enum.name(): "DESIGN_REPORT", ..., "FIN_MARKING_GUIDE".
[[nodiscard]] std::string_view printableKindName(PrintableKind kind) noexcept;

/// The kind by its Enum.name() (exactly), or nullopt.
[[nodiscard]] std::optional<PrintableKind> printableKindFromName(std::string_view name) noexcept;

/// The translation key of the description the print dialog's tree shows
/// ("OpenRocketPrintable.DesignReport", "OpenRocketPrintable.MonteCarloReport",
/// "OpenRocketPrintable.Partsdetail", "OpenRocketPrintable.Noseconetemplates",
/// "OpenRocketPrintable.Transitiontemplates", "OpenRocketPrintable.Centeringringtemplates",
/// "OpenRocketPrintable.Fintemplates", "OpenRocketPrintable.Finmarkingguide").
[[nodiscard]] std::string_view descriptionKey(PrintableKind kind) noexcept;

/// The English text of descriptionKey() (messages.properties): "Design Report", "Monte Carlo
/// analysis report", "Parts detail", "Nose Cone templates", "Transition templates", "Centering
/// Ring templates", "Fin templates" and "Fin marking guide".
[[nodiscard]] std::string_view englishDescription(PrintableKind kind) noexcept;

/// isStageSpecific(): true for PARTS_DETAIL and FIN_TEMPLATE, which are printed per stage.
[[nodiscard]] bool isStageSpecific(PrintableKind kind) noexcept;

/// Whether the print dialog's tree shows the kind checked when it opens
/// (RocketPrintTree.isInitiallySelected(), RocketPrintTree.java:191-193): every kind but
/// MONTE_CARLO_REPORT, which may take long to make.
[[nodiscard]] bool isInitiallySelected(PrintableKind kind) noexcept;

/// getPrintOrder(): 1 for DESIGN_REPORT up to 8 for FIN_MARKING_GUIDE, the declaration order.
[[nodiscard]] int printOrder(PrintableKind kind) noexcept;

/// getUnstaged(): the kinds that are not stage specific, in declaration order.
[[nodiscard]] std::vector<PrintableKind> unstagedPrintableKinds();

}  // namespace QtRocket

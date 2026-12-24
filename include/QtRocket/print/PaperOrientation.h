#pragma once

#include <array>
#include <optional>
#include <string_view>

#include "QtRocket/print/PageSize.h"

namespace QtRocket
{

/// How the paper is turned (OpenRocket's Swing gui/print/PaperOrientation): portrait, as the
/// paper sizes are given, or landscape, turned a quarter.
enum class PaperOrientation
{
    PORTRAIT,
    LANDSCAPE,
};

/// Every orientation, in declaration order (PaperOrientation.values()).
inline constexpr std::array<PaperOrientation, 2> kAllPaperOrientations{PaperOrientation::PORTRAIT,
                                                                       PaperOrientation::LANDSCAPE};

/// Java's Enum.name(): "PORTRAIT" or "LANDSCAPE", the text the preference print.paper.orientation
/// stores.
[[nodiscard]] std::string_view paperOrientationName(PaperOrientation orientation) noexcept;

/// The orientation by its Enum.name() (exactly, as Enum.valueOf), or nullopt.
[[nodiscard]] std::optional<PaperOrientation> paperOrientationFromName(
    std::string_view name) noexcept;

/// Java's toString(), the name the print settings show: "Portrait" or "Landscape". English
/// literals without a key in OpenRocket's messages.properties (the GUI translates them with
/// tr()).
[[nodiscard]] std::string_view displayName(PaperOrientation orientation) noexcept;

/// orient(Rectangle): the portrait page @p portrait as @p orientation turns it. PORTRAIT gives it
/// as it is (a read-only copy in Java); LANDSCAPE gives it turned as iText's Rectangle.rotate()
/// turns it: width and height swapped, and the rotation 90 degrees further (modulo 360).
[[nodiscard]] PageSize orient(PaperOrientation orientation, const PageSize& portrait) noexcept;

}  // namespace QtRocket

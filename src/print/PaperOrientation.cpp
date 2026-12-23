#include "QtRocket/print/PaperOrientation.h"

#include <optional>
#include <string_view>

#include "QtRocket/print/PageSize.h"

namespace QtRocket
{

std::string_view paperOrientationName(PaperOrientation orientation) noexcept
{
    switch (orientation)
    {
        case PaperOrientation::PORTRAIT:
            return "PORTRAIT";
        case PaperOrientation::LANDSCAPE:
            return "LANDSCAPE";
    }
    return "PORTRAIT";  // not reached: the switch covers every orientation
}

std::optional<PaperOrientation> paperOrientationFromName(std::string_view name) noexcept
{
    for (const PaperOrientation orientation : kAllPaperOrientations)
    {
        if (paperOrientationName(orientation) == name)
        {
            return orientation;
        }
    }
    return std::nullopt;
}

std::string_view displayName(PaperOrientation orientation) noexcept
{
    switch (orientation)
    {
        case PaperOrientation::PORTRAIT:
            return "Portrait";
        case PaperOrientation::LANDSCAPE:
            return "Landscape";
    }
    return "Portrait";  // not reached
}

PageSize orient(PaperOrientation orientation, const PageSize& portrait) noexcept
{
    if (orientation == PaperOrientation::PORTRAIT)
    {
        return portrait;
    }
    // new Rectangle(rect).rotate(): the sides swapped, the rotation a quarter turn further.
    constexpr int kQuarterTurn = 90;
    constexpr int kFullTurn    = 360;
    return {.width    = portrait.height,
            .height   = portrait.width,
            .rotation = (portrait.rotation + kQuarterTurn) % kFullTurn};
}

}  // namespace QtRocket

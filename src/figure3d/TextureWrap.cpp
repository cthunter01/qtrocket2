#include "QtRocket/figure3d/TextureWrap.h"

#include <string_view>

namespace QtRocket
{

std::string_view textureWrapName(TextureWrap wrap) noexcept
{
    switch (wrap)
    {
        case TextureWrap::REPEAT:
            return "REPEAT";
        case TextureWrap::MIRRORED_REPEAT:
            return "MIRRORED_REPEAT";
        case TextureWrap::CLAMP_TO_EDGE:
            return "CLAMP_TO_EDGE";
        case TextureWrap::CLAMP_TO_BORDER:
            return "CLAMP_TO_BORDER";
    }
    return "?";
}

}  // namespace QtRocket

#pragma once

#include "QtRocket/figure3d/RenderMode.h"

namespace QtRocket
{

/// What a 3D view draws (OpenRocket's figure3d/scene/properties/DisplaySettings): the render mode
/// (the design view's 3D entry picks it) and whether surfaces tagged as inside (hollow geometry)
/// are drawn. A plain value of the GUI thread; a view's RenderingConfiguration holds one.
class DisplaySettings
{
public:
    /// DEFAULT_RENDER_MODE
    static constexpr RenderMode kDefaultRenderMode = RenderMode::FINISHED;
    /// DEFAULT_RENDER_INTERNAL_SURFACES
    static constexpr bool kDefaultRenderInternalSurfaces = true;

    /// The defaults above (Java's field initializers).
    DisplaySettings() = default;

    [[nodiscard]] RenderMode getMode() const noexcept { return m_mode; }
    void                     setMode(RenderMode mode) noexcept { m_mode = mode; }

    /// Whether the surfaces tagged as inside are drawn (the shader's hideInnerSurfaces is its
    /// negation).
    [[nodiscard]] bool isRenderInternalSurfaces() const noexcept
    {
        return m_renderInternalSurfaces;
    }
    void setRenderInternalSurfaces(bool render) noexcept { m_renderInternalSurfaces = render; }

    /// Restores both defaults.
    void resetToDefaults() noexcept
    {
        m_mode                   = kDefaultRenderMode;
        m_renderInternalSurfaces = kDefaultRenderInternalSurfaces;
    }

private:
    RenderMode m_mode{kDefaultRenderMode};
    bool       m_renderInternalSurfaces{kDefaultRenderInternalSurfaces};
};

}  // namespace QtRocket

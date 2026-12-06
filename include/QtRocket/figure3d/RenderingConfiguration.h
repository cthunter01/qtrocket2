#pragma once

#include "QtRocket/figure3d/DisplaySettings.h"
#include "QtRocket/figure3d/GraphicsQualitySettings.h"
#include "QtRocket/figure3d/VisualEffectsSettings.h"
#include "QtRocket/util/Signal.h"

namespace QtRocket
{

/// The display, quality and visual-effects settings of one 3D view together, with the listeners
/// that redraw or rebuild after a change (OpenRocket's
/// figure3d/scene/properties/RenderingConfiguration). A view owns one; its scene, renderer and
/// dialogs read and change the three parts through the getters, and whoever changes a group of
/// values calls notifyListeners() once afterwards, as in Java (the setters do not notify).
///
/// Java's addListener()/removeListener() of Consumer<RenderingConfiguration> are
/// changed().connect() and the connection's disconnect(); notifyListeners() emits changed() with
/// this configuration.
///
/// Identity matters (the listeners hold on to it), so a configuration is neither copied nor moved;
/// copy the three settings values instead. It belongs to the GUI thread (Signal is not
/// thread-safe; QtRocket has no render thread).
class RenderingConfiguration
{
public:
    /// Every setting at its default (Java's constructor).
    RenderingConfiguration()  = default;
    ~RenderingConfiguration() = default;

    RenderingConfiguration(const RenderingConfiguration&)            = delete;
    RenderingConfiguration& operator=(const RenderingConfiguration&) = delete;
    RenderingConfiguration(RenderingConfiguration&&)                 = delete;
    RenderingConfiguration& operator=(RenderingConfiguration&&)      = delete;

    [[nodiscard]] VisualEffectsSettings& getVisualEffects() noexcept { return m_visualEffects; }
    [[nodiscard]] const VisualEffectsSettings& getVisualEffects() const noexcept
    {
        return m_visualEffects;
    }

    [[nodiscard]] GraphicsQualitySettings&       getQuality() noexcept { return m_quality; }
    [[nodiscard]] const GraphicsQualitySettings& getQuality() const noexcept { return m_quality; }

    [[nodiscard]] DisplaySettings&       getDisplay() noexcept { return m_display; }
    [[nodiscard]] const DisplaySettings& getDisplay() const noexcept { return m_display; }

    /// The listeners (Java: addListener()/removeListener()), called by notifyListeners() in the
    /// order they connected, with this configuration.
    [[nodiscard]] Signal<const RenderingConfiguration&>& changed() noexcept { return m_changed; }

    /// Tells the listeners that a related group of changes is complete (notifyListeners()).
    void notifyListeners() const;

private:
    VisualEffectsSettings                 m_visualEffects;
    GraphicsQualitySettings               m_quality;
    DisplaySettings                       m_display;
    Signal<const RenderingConfiguration&> m_changed;
};

}  // namespace QtRocket

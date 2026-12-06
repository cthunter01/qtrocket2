#pragma once

namespace QtRocket
{

/// The size of a 3D view in logical (window) pixels and in framebuffer pixels, and the conversion
/// between the two on a HiDPI screen (OpenRocket's figure3d/scene/properties/ViewportDimensions).
/// The camera takes its aspect ratio from it and the input its scale (a mouse position is logical,
/// the picking ray and glViewport are in framebuffer pixels). A plain value.
///
/// Not ported: toString() (a log text) and hashCode() (no hashed container holds one).
class ViewportDimensions
{
public:
    ViewportDimensions(int windowWidth, int windowHeight, int framebufferWidth,
                       int framebufferHeight) noexcept;

    [[nodiscard]] int getWindowWidth() const noexcept { return m_windowWidth; }
    [[nodiscard]] int getWindowHeight() const noexcept { return m_windowHeight; }
    [[nodiscard]] int getFramebufferWidth() const noexcept { return m_framebufferWidth; }
    [[nodiscard]] int getFramebufferHeight() const noexcept { return m_framebufferHeight; }

    /// Replaces all four sizes.
    void update(int windowWidth, int windowHeight, int framebufferWidth,
                int framebufferHeight) noexcept;

    /// The framebuffer's width divided by its height in float ((float) width / height), or 1 for a
    /// height of 0 or less.
    [[nodiscard]] float getAspectRatio() const noexcept;

    /// Framebuffer pixels per logical pixel across ((float) framebuffer width / window width), or 1
    /// for a window width of 0 or less.
    [[nodiscard]] float getHorizontalScale() const noexcept;

    /// Framebuffer pixels per logical pixel down, or 1 for a window height of 0 or less.
    [[nodiscard]] float getVerticalScale() const noexcept;

    /// The framebuffer pixel nearest a logical x: Java's Math.round(float) of @p windowX times
    /// getHorizontalScale() in float, i.e. floor(product + 1/2) with ties toward positive infinity
    /// (-4.5 gives -4), saturated to the int range.
    [[nodiscard]] int windowToFramebufferX(int windowX) const noexcept;

    /// The framebuffer pixel nearest a logical y, as windowToFramebufferX() with the vertical
    /// scale.
    [[nodiscard]] int windowToFramebufferY(int windowY) const noexcept;

    /// The same four sizes (Java's equals()).
    [[nodiscard]] friend bool operator==(const ViewportDimensions& a,
                                         const ViewportDimensions& b) = default;

private:
    int m_windowWidth;
    int m_windowHeight;
    int m_framebufferWidth;
    int m_framebufferHeight;
};

}  // namespace QtRocket

#pragma once

#include <optional>
#include <string>
#include <utility>

#include <QPointer>
#include <QString>

#include "HeadlessView3DSurface.h"
#include "QtRocket/gui/util/View3DAvailability.h"
#include "QtRocket/gui/util/View3DBackend.h"

class QWidget;

namespace QtRocket
{
class Preferences;
}  // namespace QtRocket

namespace QtRocket::Gui
{
class View3DSurface;
class View3DSurfaceHost;
}  // namespace QtRocket::Gui

namespace QtRocket::Gui::Test
{

/// The View3DBackend of the tests (TestGuiServices): it touches no OpenGL, so that a GUI test on
/// the offscreen platform (no OpenGL on macOS and Windows) can ask what a design window asks. It
/// offers the 3D views by the preference "Enable 3D Graphics" of its preference store, as the
/// application's backend does (View3DBackend::enabledInPreferences(): TestGuiServices leaves it
/// on, O-M6-22), answers availability() what the test set, available at first (the renderer
/// "headless", no version, no reason), and counts both questions (a window asks the first when it
/// is made and the second at its first switch to 3D). Its surfaces (makeSurface()) are headless
/// (HeadlessView3DSurface: a plain QWidget with a renderer that records the frame plans it is
/// given), and the test may have the backend make none (setMakesSurfaces()) or make surfaces that
/// fail at their first frame (setNewSurfacesFail(): an OpenGL surface whose initialization fails).
/// graphicsDescription() answers as the application's backend: not initialized before the first
/// availability(), then what the test set, never counted as a question.
class HeadlessView3DBackend final : public View3DBackend
{
public:
    /// A backend over the preference store @p preferences, which outlives it.
    explicit HeadlessView3DBackend(const Preferences& preferences) : m_preferences(&preferences) { }
    ~HeadlessView3DBackend() override                              = default;
    HeadlessView3DBackend(const HeadlessView3DBackend&)            = delete;
    HeadlessView3DBackend& operator=(const HeadlessView3DBackend&) = delete;
    HeadlessView3DBackend(HeadlessView3DBackend&&)                 = delete;
    HeadlessView3DBackend& operator=(HeadlessView3DBackend&&)      = delete;

    /// What every availability() answers from now on (a window that switches to 3D afterwards
    /// sees it).
    void setAvailability(const View3DAvailability& availability) { m_availability = availability; }
    /// setAvailability() of unavailable for @p reason (no renderer, no version), as the
    /// application's backend answers without OpenGL 3.2 or on the offscreen platform.
    void setUnavailable(const QString& reason);

    /// Whether makeSurface() makes a surface from now on (true at first); false: none, as the
    /// application's backend before part R4.
    void setMakesSurfaces(bool makes) noexcept { m_makesSurfaces = makes; }
    /// The surfaces made from now on fail at their first frame with @p reason
    /// (HeadlessView3DSurface::failAtNextFrame()); nullopt (at first): they work.
    void setNewSurfacesFail(std::optional<QString> reason)
    {
        m_newSurfaceFailure = std::move(reason);
    }
    /// The surfaces made from now on have their texture lookups broken with @p message
    /// (HeadlessView3DSurface::breakTextureLookups(): the host's scene fails as it is made);
    /// nullopt (at first): they answer.
    void setNewSurfacesBreakTextureLookups(std::optional<std::string> message)
    {
        m_newSurfaceLookupFailure = std::move(message);
    }

    /// How many times viewsOffered() and availability() were asked.
    [[nodiscard]] int viewsOfferedCalls() const noexcept { return m_viewsOfferedCalls; }
    [[nodiscard]] int availabilityCalls() const noexcept { return m_availabilityCalls; }
    /// How many times makeSurface() was asked, and how many surfaces it made.
    [[nodiscard]] int makeSurfaceCalls() const noexcept { return m_makeSurfaceCalls; }
    [[nodiscard]] int surfacesMade() const noexcept { return m_surfacesMade; }
    /// The last surface made, while it exists (its host deletes it after a failure).
    [[nodiscard]] HeadlessView3DSurface* lastSurface() const noexcept
    {
        return m_lastSurface.data();
    }

    /// "Enable 3D Graphics" of the preference store, counted.
    [[nodiscard]] bool viewsOffered() override;
    /// What setAvailability() set (available, the renderer "headless", at first), counted.
    [[nodiscard]] View3DAvailability availability() override;
    /// A HeadlessView3DSurface of @p host, a child of @p parent (unless setMakesSurfaces(false)),
    /// counted.
    [[nodiscard]] View3DSurface* makeSurface(QWidget& parent, View3DSurfaceHost& host) override;
    [[nodiscard]] QString        graphicsDescription() const override;

private:
    const Preferences* m_preferences;
    View3DAvailability m_availability{
        .available = true, .renderer = QStringLiteral("headless"), .version = {}, .reason = {}};
    int                             m_viewsOfferedCalls = 0;
    int                             m_availabilityCalls = 0;
    bool                            m_makesSurfaces     = true;
    std::optional<QString>          m_newSurfaceFailure;
    std::optional<std::string>      m_newSurfaceLookupFailure;
    int                             m_makeSurfaceCalls = 0;
    int                             m_surfacesMade     = 0;
    QPointer<HeadlessView3DSurface> m_lastSurface;
};

}  // namespace QtRocket::Gui::Test

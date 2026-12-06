#pragma once

#include <QString>

#include "QtRocket/gui/util/View3DAvailability.h"
#include "QtRocket/gui/util/View3DBackend.h"

namespace QtRocket
{
class Preferences;
}  // namespace QtRocket

namespace QtRocket::Gui::Test
{

/// The View3DBackend of the tests (TestGuiServices): it touches no OpenGL, so that a GUI test on
/// the offscreen platform (no OpenGL on macOS and Windows) can ask what a design window asks. It
/// offers the 3D views by the preference "Enable 3D Graphics" of its preference store, as the
/// application's backend does (View3DBackend::enabledInPreferences(): TestGuiServices leaves it
/// on, O-M6-22), answers availability() what the test set, available at first (the renderer
/// "headless", no version, no reason), and counts both questions (a window asks the first when it
/// is made and the second at its first switch to 3D). Milestone 6 run 3 (part H1) gives it the
/// headless surface: a plain QWidget with a renderer that records the frames it is given.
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

    /// How many times viewsOffered() and availability() were asked.
    [[nodiscard]] int viewsOfferedCalls() const noexcept { return m_viewsOfferedCalls; }
    [[nodiscard]] int availabilityCalls() const noexcept { return m_availabilityCalls; }

    /// "Enable 3D Graphics" of the preference store, counted.
    [[nodiscard]] bool viewsOffered() override;
    /// What setAvailability() set (available, the renderer "headless", at first), counted.
    [[nodiscard]] View3DAvailability availability() override;

private:
    const Preferences* m_preferences;
    View3DAvailability m_availability{
        .available = true, .renderer = QStringLiteral("headless"), .version = {}, .reason = {}};
    int m_viewsOfferedCalls = 0;
    int m_availabilityCalls = 0;
};

}  // namespace QtRocket::Gui::Test

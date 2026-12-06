#pragma once

#include <QString>

#include "QtRocket/gui/util/View3DAvailability.h"
#include "QtRocket/gui/util/View3DBackend.h"

namespace QtRocket::Gui::Test
{

/// The View3DBackend of the tests (TestGuiServices): it touches no OpenGL, so that a GUI test on
/// the offscreen platform (no OpenGL on macOS and Windows) can ask what a design window asks. It
/// answers what the test set, available at first (the renderer "headless", no version, no
/// reason), and counts the questions (a window asks once, when it is made). Milestone 6 run 3
/// (part H1) gives it the headless surface: a plain QWidget with a renderer that records the
/// frames it is given.
class HeadlessView3DBackend final : public View3DBackend
{
public:
    HeadlessView3DBackend()                                        = default;
    ~HeadlessView3DBackend() override                              = default;
    HeadlessView3DBackend(const HeadlessView3DBackend&)            = delete;
    HeadlessView3DBackend& operator=(const HeadlessView3DBackend&) = delete;
    HeadlessView3DBackend(HeadlessView3DBackend&&)                 = delete;
    HeadlessView3DBackend& operator=(HeadlessView3DBackend&&)      = delete;

    /// What every availability() answers from now on (a window made afterwards sees it).
    void setAvailability(const View3DAvailability& availability) { m_availability = availability; }
    /// setAvailability() of unavailable for @p reason (no renderer, no version), as the
    /// application's backend answers without OpenGL 3.2 or with 3D graphics turned off.
    void setUnavailable(const QString& reason);

    /// How many times availability() was asked.
    [[nodiscard]] int availabilityCalls() const noexcept { return m_availabilityCalls; }

    /// What setAvailability() set (available, the renderer "headless", at first), counted.
    [[nodiscard]] View3DAvailability availability() override;

private:
    View3DAvailability m_availability{
        .available = true, .renderer = QStringLiteral("headless"), .version = {}, .reason = {}};
    int m_availabilityCalls = 0;
};

}  // namespace QtRocket::Gui::Test

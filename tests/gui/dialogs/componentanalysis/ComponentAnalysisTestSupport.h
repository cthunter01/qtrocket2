#pragma once

// What the tests of the component analysis dialog share (dialogs/componentanalysis/): a design with
// its design view, as a design window has them, over which the dialog is made, and the designs the
// tests take: TestRockets' Estes Alpha III with a motor (made without a file) and "A simple model
// rocket" (loaded and settled as the core's goldens and A's pins take it).

#include <memory>
#include <optional>

#include "QtRocket/gui/dialogs/componentanalysis/ComponentAnalysisDialog.h"
#include "QtRocket/gui/figure/RocketPanel.h"
#include "TestGuiServices.h"

namespace QtRocket
{
class OpenRocketDocument;
class Rocket;
}  // namespace QtRocket

namespace QtRocket::Gui::Test
{

/// TestRockets' Estes Alpha III (QtRocket::Test::TestEstesAlphaIII) with its first test
/// configuration selected: a C6 in the motor mount, so that the Stability table has a motor row.
[[nodiscard]] std::unique_ptr<OpenRocketDocument> caEstesAlphaIIIDocument();

/// "A simple model rocket" of the examples, loaded and settled (QtRocket::Test::
/// loadSettledGoldenExample()); a test failure and a new rocket when it cannot be loaded.
[[nodiscard]] std::unique_ptr<OpenRocketDocument> caSimpleModelRocketDocument();

/// A design and its design view without a window (a RocketPanel over the document; no selection
/// model, no estimate), with the test services, for a component analysis dialog. The dialogs it
/// makes must go before it.
class CADesignView
{
public:
    explicit CADesignView(std::unique_ptr<OpenRocketDocument> document);
    ~CADesignView();
    CADesignView(const CADesignView&)            = delete;
    CADesignView& operator=(const CADesignView&) = delete;
    CADesignView(CADesignView&&)                 = delete;
    CADesignView& operator=(CADesignView&&)      = delete;

    [[nodiscard]] TestGuiServices&    services() noexcept { return m_services; }
    [[nodiscard]] OpenRocketDocument& document() const noexcept { return *m_document; }
    [[nodiscard]] Rocket&             rocket() const;
    [[nodiscard]] RocketPanel&        panel() const noexcept { return *m_panel; }

    /// A dialog of the design (not shown) started from @p settings, a window of its own (no
    /// parent), which the test deletes.
    [[nodiscard]] std::unique_ptr<ComponentAnalysisDialog> makeDialog(
        const std::optional<ComponentAnalysisDialog::Settings>& settings = std::nullopt);

private:
    TestGuiServices                     m_services;
    std::unique_ptr<OpenRocketDocument> m_document;
    std::unique_ptr<RocketPanel>        m_panel;
};

}  // namespace QtRocket::Gui::Test

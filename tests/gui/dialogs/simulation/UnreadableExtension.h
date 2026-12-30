#pragma once

#include <memory>
#include <utility>

#include "QtRocket/simulation/SimulationConditions.h"
#include "QtRocket/simulation/extension/AbstractSimulationExtension.h"
#include "QtRocket/simulation/extension/SimulationExtension.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Config.h"

namespace QtRocket::Gui::Test
{

/// An extension of the tests, safe for an analysis, whose configuration cannot be read any more
/// once @p broken is true (a BugError, "the configuration cannot be read"): the cache of the Monte
/// Carlo analyses reads it when it keeps a result. The runs read it too, so a test breaks it only
/// once the last trajectory has come back well.
class UnreadableExtension final : public AbstractSimulationExtension
{
public:
    explicit UnreadableExtension(std::shared_ptr<bool> broken)
      : AbstractSimulationExtension("test.UnreadableExtension", "Unreadable extension"),
        m_broken(std::move(broken))
    {
    }

    [[nodiscard]] bool isMonteCarloSafe() const override { return true; }

    void initialize(SimulationConditions& /*conditions*/) override { }

    [[nodiscard]] Config getConfig() const override
    {
        if (*m_broken)
        {
            bug("the configuration cannot be read");
        }
        return AbstractSimulationExtension::getConfig();
    }

    [[nodiscard]] std::unique_ptr<SimulationExtension> clone() const override
    {
        return std::make_unique<UnreadableExtension>(*this);
    }

private:
    std::shared_ptr<bool> m_broken;
};

}  // namespace QtRocket::Gui::Test

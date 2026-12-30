#pragma once

#include <cstddef>
#include <cstdint>
#include <exception>
#include <memory>
#include <stdexcept>
#include <stop_token>
#include <utility>
#include <vector>

#include "QtRocket/gui/util/SimulationExecutor.h"

class QObject;

namespace QtRocket
{
class RunSampleListener;
class SimulationListener;
class SimulationRun;
}  // namespace QtRocket

namespace QtRocket::Gui::Test
{

/// A SimulationExecutor of the tests with one fault, for what a caller of many jobs does with a
/// defect of the program between them: its @p call-th submit() (1: the first) goes wrong as its
/// Fault says; everything else is handed on to another executor, which outlives it.
class FaultyExecutor final : public SimulationExecutor
{
public:
    enum class Fault : std::uint8_t
    {
        REFUSES,        ///< submit() throws a Refusal, and there is no such job
        REPORTS_TWICE,  ///< the job's finished() is called twice, one right after the other
    };

    /// What a refused submission throws.
    class Refusal final : public std::runtime_error
    {
    public:
        Refusal() : std::runtime_error("the executor refused the job") { }
    };

    FaultyExecutor(SimulationExecutor& inner, Fault fault, std::size_t call)
      : m_inner(&inner), m_fault(fault), m_call(call)
    {
    }

    [[nodiscard]] JobId submit(const QObject* window, std::shared_ptr<SimulationRun> run,
                               std::shared_ptr<RunSampleListener>               sampler,
                               std::vector<std::shared_ptr<SimulationListener>> extraListeners,
                               std::stop_source stopSource, Callbacks callbacks) override
    {
        if (++m_submissions == m_call)
        {
            if (m_fault == Fault::REFUSES)
            {
                throw Refusal();
            }
            callbacks.finished =
                [finished = std::move(callbacks.finished)](const std::exception_ptr& exception) {
                    finished(exception);
                    finished(exception);
                };
        }
        return m_inner->submit(window, std::move(run), std::move(sampler),
                               std::move(extraListeners), std::move(stopSource),
                               std::move(callbacks));
    }
    void               cancel(JobId job) override { m_inner->cancel(job); }
    void               cancelAll(const QObject* window) override { m_inner->cancelAll(window); }
    void               abandon(JobId job) override { m_inner->abandon(job); }
    void               abandonAll(const QObject* window) override { m_inner->abandonAll(window); }
    [[nodiscard]] bool isPending(JobId job) const override { return m_inner->isPending(job); }
    [[nodiscard]] bool isHandingOver() const override { return m_inner->isHandingOver(); }
    [[nodiscard]] std::size_t threadCount() const noexcept override
    {
        return m_inner->threadCount();
    }

private:
    SimulationExecutor* m_inner;
    Fault               m_fault;
    std::size_t         m_call;
    std::size_t         m_submissions{0};
};

}  // namespace QtRocket::Gui::Test

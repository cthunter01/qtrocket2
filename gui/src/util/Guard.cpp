#include "QtRocket/gui/util/Guard.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdio>
#include <exception>
#include <iterator>
#include <mutex>
#include <span>
#include <utility>
#include <vector>

#include <QByteArray>
#include <QString>
#include <QUnhandledException>

#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

namespace
{

/// The hook, whether it is running, and the failures kept, guarded by a mutex (the hook is called
/// outside it).
struct HookState
{
    std::mutex  mutex;
    Guard::Hook hook;
    bool        handling = false;
    /// The first recentCount are the failures kept, the latest last.
    std::array<Guard::RecentFailure, Guard::kMostRecentFailures> recent;
    std::size_t                                                  recentCount = 0;
};

HookState& hookState()
{
    static HookState s_state;
    return s_state;
}

/// Keeps @p failure, the latest now. Copies only what QString shares, so that it takes no memory.
void keep(const Guard::Failure& failure)
{
    HookState&             state = hookState();
    const std::scoped_lock lock(state.mutex);
    const std::span        kept = std::span(state.recent).first(state.recentCount);
    const auto             same = std::ranges::find_if(
        kept, [&](const Guard::RecentFailure& recent) { return recent.failure.isSameAs(failure); });
    if (same != kept.end())
    {
        ++same->count;
        std::ranges::rotate(same, std::next(same), kept.end());
        return;
    }
    if (state.recentCount < state.recent.size())
    {
        ++state.recentCount;
    }
    else
    {
        std::ranges::rotate(state.recent, std::next(state.recent.begin()));
    }
    state.recent.at(state.recentCount - 1) = {.failure = failure, .count = 1};
}

/// Keeps an exception that could not be read, for want of memory; never throws.
void keepUnreadable(const QString& context) noexcept
{
    try
    {
        Guard::Failure failure;
        // The text is part of the program: it takes no memory either.
        failure.message = QStringLiteral("an exception that could not be read (no memory left)");
        failure.context = context;
        keep(failure);
    }
    catch (...)
    {
        static_cast<void>(std::fputs("QtRocket: an internal error could not be kept\n", stderr));
    }
}

/// Writes @p text and a line end to the standard error; never throws.
void writeToStandardError(const QString& text) noexcept
{
    try
    {
        const QByteArray bytes = (text + QStringLiteral("\n")).toUtf8();
        static_cast<void>(std::fputs(bytes.constData(), stderr));
    }
    catch (...)
    {
        static_cast<void>(std::fputs("QtRocket: internal error\n", stderr));
    }
}

/// Marks the hook as running for as long as it lives, if it was not already.
class HandlingScope
{
public:
    explicit HandlingScope(HookState& state) : m_state(state)
    {
        const std::scoped_lock lock(m_state.mutex);
        if (!m_state.handling)
        {
            // The copy first: should it throw, the hook is not running.
            m_hook           = m_state.hook;
            m_entered        = true;
            m_state.handling = true;
        }
    }
    ~HandlingScope()
    {
        if (m_entered)
        {
            const std::scoped_lock lock(m_state.mutex);
            m_state.handling = false;
        }
    }
    HandlingScope(const HandlingScope&)            = delete;
    HandlingScope& operator=(const HandlingScope&) = delete;
    HandlingScope(HandlingScope&&)                 = delete;
    HandlingScope& operator=(HandlingScope&&)      = delete;

    /// False when the hook was already running.
    [[nodiscard]] bool entered() const noexcept { return m_entered; }
    /// The hook to call (empty for the default).
    [[nodiscard]] const Guard::Hook& hook() const noexcept { return m_hook; }

private:
    HookState&  m_state;
    bool        m_entered = false;
    Guard::Hook m_hook;
};

}  // namespace

bool Guard::Failure::isSameAs(const Failure& other) const noexcept
{
    if (kind != other.kind || context != other.context)
    {
        return false;
    }
    return file.isEmpty() ? other.file.isEmpty() && message == other.message
                          : file == other.file && line == other.line;
}

Guard::Hook Guard::setHook(Hook hook)
{
    HookState&             state = hookState();
    const std::scoped_lock lock(state.mutex);
    return std::exchange(state.hook, std::move(hook));
}

void Guard::report(const Failure& failure) noexcept
{
    try
    {
        // First of all, as nothing after it may be reached.
        if (!failure.kept)
        {
            keep(failure);
        }
        const HandlingScope scope(hookState());
        if (!scope.entered())
        {
            // A failure while the hook handles another one (OpenRocket logs and ignores it).
            writeToStandardError(describe(failure));
            return;
        }
        if (scope.hook())
        {
            Failure reported = failure;
            reported.kept    = true;
            // What the hook throws is a failure while it runs, like any other; and the one it was
            // given has not been shown then.
            if (!run([&] { scope.hook()(reported); },
                     QStringLiteral("Reporting an internal error")))
            {
                writeToStandardError(describe(failure));
            }
        }
        else
        {
            writeToStandardError(describe(failure));
        }
    }
    catch (...)
    {
        static_cast<void>(
            std::fputs("QtRocket: internal error while reporting an internal error\n", stderr));
    }
}

void Guard::reportCurrentException(const QString& context) noexcept
{
    try
    {
        report(failureOf(std::current_exception(), context));
    }
    catch (...)
    {
        // No memory for its message.
        keepUnreadable(context);
        static_cast<void>(std::fputs("QtRocket: internal error\n", stderr));
    }
}

void Guard::reportErrorCondition(const QString& message, const QString& context) noexcept
{
    try
    {
        Failure failure;
        failure.kind    = Failure::Kind::ERROR_CONDITION;
        failure.message = message;
        failure.context = context;
        report(failure);
    }
    catch (...)
    {
        static_cast<void>(std::fputs("QtRocket: internal error\n", stderr));
    }
}

std::vector<Guard::RecentFailure> Guard::recentFailures()
{
    HookState&             state = hookState();
    const std::scoped_lock lock(state.mutex);
    const std::span        kept = std::span(state.recent).first(state.recentCount);
    return {kept.begin(), kept.end()};
}

void Guard::forgetRecentFailures() noexcept
{
    HookState&             state = hookState();
    const std::scoped_lock lock(state.mutex);
    state.recent.fill({});
    state.recentCount = 0;
}

Guard::Failure Guard::failureOf(const std::exception_ptr& exception, const QString& context)
{
    Failure failure;
    failure.context = context;
    if (!exception)
    {
        failure.message = QStringLiteral("unknown exception");
        return failure;
    }
    try
    {
        std::rethrow_exception(exception);
    }
    catch (const BugError& error)
    {
        failure.kind     = Failure::Kind::BUG;
        failure.message  = QString::fromUtf8(error.what());
        failure.file     = QString::fromUtf8(error.where().file_name());
        failure.line     = static_cast<int>(error.where().line());
        failure.function = QString::fromUtf8(error.where().function_name());
    }
    catch (const QUnhandledException& error)
    {
        if (error.exception())
        {
            return failureOf(error.exception(), context);
        }
        failure.kind    = Failure::Kind::EXCEPTION;
        failure.message = QString::fromUtf8(error.what());
    }
    catch (const std::exception& error)
    {
        failure.kind    = Failure::Kind::EXCEPTION;
        failure.message = QString::fromUtf8(error.what());
    }
    catch (...)
    {
        failure.kind    = Failure::Kind::UNKNOWN;
        failure.message = QStringLiteral("unknown exception");
    }
    return failure;
}

QString Guard::describe(const Failure& failure)
{
    QString text = QStringLiteral("QtRocket: internal error: ") + failure.message;
    if (!failure.context.isEmpty())
    {
        text += QStringLiteral(" (in ") + failure.context + QStringLiteral(")");
    }
    return text;
}

}  // namespace QtRocket::Gui

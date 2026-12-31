#include "QtRocket/gui/app/StartupGuard.h"

#include <functional>
#include <utility>

#include <QCoreApplication>
#include <QMetaObject>
#include <QString>
#include <QThread>
#include <Qt>

#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/UserPrompts.h"

namespace QtRocket::Gui
{

namespace
{

/// Installs a hook for as long as it lives, then puts the one before back.
class HookScope
{
public:
    explicit HookScope(Guard::Hook hook) : m_previous(Guard::setHook(std::move(hook))) { }
    ~HookScope() { static_cast<void>(Guard::setHook(std::move(m_previous))); }
    HookScope(const HookScope&)            = delete;
    HookScope& operator=(const HookScope&) = delete;
    HookScope(HookScope&&)                 = delete;
    HookScope& operator=(HookScope&&)      = delete;

private:
    Guard::Hook m_previous;
};

}  // namespace

int StartupGuard::run(UserPrompts& prompts, const std::function<int()>& start,
                      const std::function<void()>& quit)
{
    const HookScope hook([&prompts, &quit](const Guard::Failure& failure) {
        QCoreApplication* const application = QCoreApplication::instance();
        if (application != nullptr && QThread::currentThread() != application->thread())
        {
            // As ApplicationSession's hook: no dialog on another thread.
            static_cast<void>(QMetaObject::invokeMethod(
                application, [failure] { Guard::report(failure); }, Qt::QueuedConnection));
            return;
        }
        if (prompts.showInternalError(nullptr, failure) == UserPrompts::InternalErrorAnswer::QUIT &&
            quit)
        {
            quit();
        }
    });
    int             exitCode = kStartupFailureExitCode;
    static_cast<void>(Guard::run([&] { exitCode = start(); }, QStringLiteral("Start-up")));
    return exitCode;
}

}  // namespace QtRocket::Gui

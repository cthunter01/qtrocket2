#include "QtRocket/gui/figure3d/QtMessageHold.h"

#include <cstring>
#include <mutex>
#include <utility>
#include <vector>

#include <QMessageLogContext>
#include <QString>

#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

namespace
{

/// The hold's state, shared with the message handler, which Qt may call from any thread.
struct HoldState
{
    std::mutex           mutex;
    bool                 holding  = false;
    QtMessageHandler     previous = nullptr;
    std::vector<QString> messages;
};

[[nodiscard]] HoldState& holdState()
{
    static HoldState s_state;
    return s_state;
}

/// @p message as release() gives it.
[[nodiscard]] QString describe(const QMessageLogContext& context, const QString& message)
{
    if (context.category == nullptr || std::strcmp(context.category, "default") == 0)
    {
        return message;
    }
    return QString::fromUtf8(context.category) + QStringLiteral(": ") + message;
}

/// The message handler while a hold lives: a warning or critical message is held, any other goes
/// on to the handler before.
void holdMessage(QtMsgType type, const QMessageLogContext& context, const QString& message)
{
    HoldState&       state    = holdState();
    QtMessageHandler previous = nullptr;
    {
        const std::scoped_lock lock(state.mutex);
        if (state.holding && (type == QtWarningMsg || type == QtCriticalMsg))
        {
            state.messages.push_back(describe(context, message));
            return;
        }
        previous = state.previous;
    }
    if (previous != nullptr)
    {
        previous(type, context, message);
    }
}

}  // namespace

QtMessageHold::QtMessageHold()
{
    HoldState&             state = holdState();
    const std::scoped_lock lock(state.mutex);
    QTROCKET_ASSERT(!state.holding);
    state.messages.clear();
    state.holding  = true;
    state.previous = qInstallMessageHandler(&holdMessage);
}

QtMessageHold::~QtMessageHold()
{
    static_cast<void>(release());
}

std::vector<QString> QtMessageHold::release()
{
    if (!m_holding)
    {
        return {};
    }
    HoldState&             state = holdState();
    const std::scoped_lock lock(state.mutex);
    static_cast<void>(qInstallMessageHandler(state.previous));
    state.previous = nullptr;
    state.holding  = false;
    m_holding      = false;
    return std::exchange(state.messages, {});
}

}  // namespace QtRocket::Gui

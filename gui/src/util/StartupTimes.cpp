#include "QtRocket/gui/util/StartupTimes.h"

#include <chrono>
#include <optional>

#include <QString>

namespace QtRocket::Gui
{

QString StartupTimes::text() const
{
    QString    text;
    const auto add = [&text](const QString&                                  name,
                             const std::optional<std::chrono::milliseconds>& duration) {
        if (duration.has_value())
        {
            text += QStringLiteral("%1%2 %3 ms")
                        .arg(text.isEmpty() ? QString() : QStringLiteral(", "), name)
                        .arg(duration->count());
        }
    };
    add(QStringLiteral("application"), application);
    add(QStringLiteral("data"), data);
    add(QStringLiteral("first window"), firstWindow);
    return text;
}

}  // namespace QtRocket::Gui

#include "QtRocket/gui/app/ScaleFactorEnvironment.h"

#include <optional>

#include <QByteArray>
#include <QtEnvironmentVariables>

#include "QtRocket/gui/settings/UiPreferences.h"

namespace QtRocket::Gui
{

ScaleFactorEnvironment::ScaleFactorEnvironment(double uiScale)
  : m_wasSet(qEnvironmentVariableIsSet(kVariable)), m_original(qgetenv(kVariable))
{
    if (const std::optional<QByteArray> factor =
            UiPreferences::scaleFactorVariable(uiScale, m_original);
        factor.has_value())
    {
        m_applied = qputenv(kVariable, *factor);
    }
}

ScaleFactorEnvironment::~ScaleFactorEnvironment()
{
    restore();
}

void ScaleFactorEnvironment::restore()
{
    if (!m_applied)
    {
        return;
    }
    m_applied = false;
    if (m_wasSet)
    {
        static_cast<void>(qputenv(kVariable, m_original));
    }
    else
    {
        static_cast<void>(qunsetenv(kVariable));
    }
}

}  // namespace QtRocket::Gui

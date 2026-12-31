#include "QtRocket/gui/util/UserPrompts.h"

#include <utility>

#include "QtRocket/gui/util/SystemInformation.h"

namespace QtRocket::Gui
{

void UserPrompts::setSystemInformationSource(SystemInformationSource source)
{
    m_systemInformation = std::move(source);
}

SystemInformation UserPrompts::systemInformation() const
{
    return m_systemInformation ? m_systemInformation() : SystemInformation::gather();
}

}  // namespace QtRocket::Gui

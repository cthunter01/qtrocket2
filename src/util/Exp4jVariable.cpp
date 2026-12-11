#include "QtRocket/util/Exp4jVariable.h"

#include <limits>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "QtRocket/util/BugError.h"

namespace QtRocket
{

Exp4jVariable::Exp4jVariable(std::string name)
  : Exp4jVariable(std::move(name), Primary::PLACEHOLDER, std::numeric_limits<double>::quiet_NaN(),
                  nullptr, std::numeric_limits<double>::quiet_NaN(),
                  std::numeric_limits<double>::quiet_NaN())
{
}

Exp4jVariable::Exp4jVariable(std::string name, double value)
  : Exp4jVariable(std::move(name), Primary::DOUBLE, value, nullptr,
                  std::numeric_limits<double>::quiet_NaN(),
                  std::numeric_limits<double>::quiet_NaN())
{
}

Exp4jVariable::Exp4jVariable(std::string name, Primary primary, double value,
                             std::shared_ptr<const std::vector<double>> values, double start,
                             double step)
  : m_name(std::move(name)),
    m_primary(primary),
    m_double(value),
    m_array(std::move(values)),
    m_start(start),
    m_step(step)
{
}

Exp4jVariable Exp4jVariable::array(std::string name, std::vector<double> values, double start,
                                   double step)
{
    QTROCKET_ASSERT(!values.empty());
    const double first = values.front();
    return {std::move(name), Primary::ARRAY,
            first,           std::make_shared<const std::vector<double>>(std::move(values)),
            start,           step};
}

std::span<const double> Exp4jVariable::arrayValue() const noexcept
{
    if (m_array)
    {
        return *m_array;
    }
    return {&m_double, 1};
}

}  // namespace QtRocket

#include "QtRocket/util/Exp4jCustomFunction.h"

#include <cstddef>
#include <format>
#include <string>
#include <string_view>
#include <utility>

#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Exp4jCalculable.h"
#include "QtRocket/util/Exp4jVariable.h"
#include "QtRocket/util/Strings.h"

namespace QtRocket
{

Exp4jCustomFunction::Exp4jCustomFunction(std::string name, std::size_t argumentCount, Body body)
  : m_name(std::move(name)), m_argumentCount(argumentCount), m_body(std::move(body))
{
}

Result<Exp4jCustomFunction> Exp4jCustomFunction::create(std::string name, std::size_t argumentCount,
                                                        Body body)
{
    QTROCKET_ASSERT(body != nullptr);
    // The constructor's loop over Function.values(): value.equalsIgnoreCase(f.toString()).
    for (const std::string_view function : Exp4jCalculable::kFunctionNames)
    {
        if (Strings::javaEqualsIgnoreCase(name, function))
        {
            return fail(ErrorCode::INVALID_ARGUMENT,
                        std::format("InvalidCustomFunctionException: {} is already reserved as a "
                                    "function name",
                                    name));
        }
    }
    return Exp4jCustomFunction{std::move(name), argumentCount, std::move(body)};
}

Exp4jVariable Exp4jCustomFunction::apply(Arguments arguments) const
{
    return m_body(arguments);
}

}  // namespace QtRocket

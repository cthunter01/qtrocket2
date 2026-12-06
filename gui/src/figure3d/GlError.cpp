#include "QtRocket/gui/figure3d/GlError.h"

#include <source_location>
#include <string>

#include "QtRocket/gui/figure3d/GlErrors.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

std::string GlError::message() const
{
    return "OpenGL error during '" + operation + "': " + GlErrors::errorStrings(errorCodes);
}

Error GlError::toError(std::source_location where) const
{
    return Error{.code = ErrorCode::UNKNOWN, .message = message(), .where = where};
}

}  // namespace QtRocket::Gui

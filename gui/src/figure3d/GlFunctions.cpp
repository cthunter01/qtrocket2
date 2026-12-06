#include "QtRocket/gui/figure3d/GlFunctions.h"

#include <format>

#include <QOpenGLContext>
#include <QOpenGLFunctions_3_2_Core>
#include <QOpenGLVersionFunctionsFactory>
#include <QSurfaceFormat>

#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

Result<GlFunctions> GlFunctions::current()
{
    QOpenGLContext* const context = QOpenGLContext::currentContext();
    if (context == nullptr)
    {
        return fail(ErrorCode::UNKNOWN, "no OpenGL context is current");
    }
    if (context->isOpenGLES())
    {
        return fail(ErrorCode::UNKNOWN,
                    "the current OpenGL context is OpenGL ES, not desktop OpenGL");
    }
    auto* const functions = QOpenGLVersionFunctionsFactory::get<QOpenGLFunctions_3_2_Core>(context);
    if (functions == nullptr || !functions->initializeOpenGLFunctions())
    {
        const QSurfaceFormat format = context->format();
        return fail(
            ErrorCode::UNKNOWN,
            std::format("the current OpenGL context ({}.{}) has no OpenGL 3.2 core functions",
                        format.majorVersion(), format.minorVersion()));
    }
    return GlFunctions(*context, *functions);
}

GlFunctions::GlFunctions(QOpenGLContext& context, QOpenGLFunctions_3_2_Core& functions) noexcept
  : m_context(&context), m_functions(&functions)
{
}

bool GlFunctions::isCurrent() const noexcept
{
    const QOpenGLContext* const context = m_context.data();
    return context != nullptr && QOpenGLContext::currentContext() == context;
}

GLuint GlFunctions::defaultFramebuffer() const
{
    const QOpenGLContext* const context = m_context.data();
    QTROCKET_ASSERT(context != nullptr && QOpenGLContext::currentContext() == context);
    return context->defaultFramebufferObject();
}

}  // namespace QtRocket::Gui

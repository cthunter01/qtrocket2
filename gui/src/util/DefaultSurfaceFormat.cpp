#include "QtRocket/gui/util/DefaultSurfaceFormat.h"

#include <QSurfaceFormat>

namespace QtRocket::Gui
{

QSurfaceFormat DefaultSurfaceFormat::format()
{
    QSurfaceFormat format;
    // OpenRocket's GLData.api = GL: desktop OpenGL, never OpenGL ES.
    format.setRenderableType(QSurfaceFormat::OpenGL);
    format.setVersion(3, 2);
    format.setProfile(QSurfaceFormat::CoreProfile);
    format.setDepthBufferSize(24);
    format.setStencilBufferSize(8);
    format.setSamples(0);
    return format;
}

void DefaultSurfaceFormat::apply()
{
    QSurfaceFormat::setDefaultFormat(format());
}

}  // namespace QtRocket::Gui

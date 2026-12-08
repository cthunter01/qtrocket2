#include "QtRocket/gui/figure3d/GlSceneState.h"

#include <QOpenGLFunctions_3_2_Core>

#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

void GlSceneState::configure(const GlFunctions& gl)
{
    QTROCKET_ASSERT(gl.isCurrent());
    gl->glEnable(GL_DEPTH_TEST);
    gl->glEnable(GL_CULL_FACE);
    gl->glEnable(GL_FRAMEBUFFER_SRGB);
}

}  // namespace QtRocket::Gui

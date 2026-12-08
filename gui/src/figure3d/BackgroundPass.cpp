#include "QtRocket/gui/figure3d/BackgroundPass.h"

#include <utility>

#include <QOpenGLFunctions_3_2_Core>

#include "QtRocket/figure3d/FramePlan.h"
#include "QtRocket/figure3d/Vector4f.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"

namespace QtRocket::Gui
{

BackgroundPass::BackgroundPass(GlFunctions gl) : m_gl(std::move(gl)) { }

void BackgroundPass::render(const FramePlan& plan) const
{
    const Vector4f& color = plan.clearColor();
    if (plan.frame().renderBackground)
    {
        // clearRenderTarget(): "Every BackgroundPass branch clears depth before drawing its
        // background"; then the solid colour's branch, opaque (the plan's alpha is 1).
        m_gl->glClear(GL_COLOR_BUFFER_BIT);
    }
    m_gl->glClearColor(color.x, color.y, color.z, color.w);
    m_gl->glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

}  // namespace QtRocket::Gui

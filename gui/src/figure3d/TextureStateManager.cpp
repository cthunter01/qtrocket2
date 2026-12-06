#include "QtRocket/gui/figure3d/TextureStateManager.h"

#include <cstddef>
#include <map>
#include <optional>
#include <utility>

#include <QOpenGLFunctions_3_2_Core>

#include "QtRocket/gui/figure3d/GlFunctions.h"

namespace QtRocket::Gui
{

TextureStateManager::TextureStateManager(GlFunctions gl) : m_gl(std::move(gl)) { }

void TextureStateManager::bindTexture(int unit, GLenum textureType, GLuint textureId)
{
    if (unit < 0 || unit >= kMaxTextureUnits)
    {
        return;
    }
    // Only switch the texture unit if necessary.
    if (m_activeTextureUnit != unit)
    {
        m_gl->glActiveTexture(GL_TEXTURE0 + static_cast<GLenum>(unit));
        m_activeTextureUnit = unit;
    }
    std::optional<GLuint>& bound =
        m_boundTexturesByType[textureType].at(static_cast<std::size_t>(unit));
    // Only bind if not already bound.
    if (bound != textureId)
    {
        m_gl->glBindTexture(textureType, textureId);
        bound = textureId;
    }
}

void TextureStateManager::setTextureParams(GLenum textureType, GLuint textureId, GLint wrapS,
                                           GLint wrapT, GLint minFilter, GLint magFilter)
{
    TextureParams& params = m_textureParams[std::pair(textureType, textureId)];
    if (params.wrapS != wrapS)
    {
        m_gl->glTexParameteri(textureType, GL_TEXTURE_WRAP_S, wrapS);
        params.wrapS = wrapS;
    }
    if (params.wrapT != wrapT)
    {
        m_gl->glTexParameteri(textureType, GL_TEXTURE_WRAP_T, wrapT);
        params.wrapT = wrapT;
    }
    if (params.minFilter != minFilter)
    {
        m_gl->glTexParameteri(textureType, GL_TEXTURE_MIN_FILTER, minFilter);
        params.minFilter = minFilter;
    }
    if (params.magFilter != magFilter)
    {
        m_gl->glTexParameteri(textureType, GL_TEXTURE_MAG_FILTER, magFilter);
        params.magFilter = magFilter;
    }
}

void TextureStateManager::reset()
{
    m_boundTexturesByType.clear();
    m_textureParams.clear();
    // The next bind selects the real active unit: direct paths (the full-screen quad's, the
    // passes') may have changed it behind this cache.
    m_activeTextureUnit.reset();
}

void TextureStateManager::evictTexture(GLuint textureId)
{
    if (textureId == 0)
    {
        return;
    }
    for (auto& entry : m_boundTexturesByType)
    {
        for (std::optional<GLuint>& bound : entry.second)
        {
            if (bound == textureId)
            {
                bound.reset();
            }
        }
    }
    std::erase_if(m_textureParams,
                  [textureId](const auto& entry) { return entry.first.second == textureId; });
}

}  // namespace QtRocket::Gui

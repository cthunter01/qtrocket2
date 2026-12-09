#include "HeadlessView3DSurface.h"

#include <algorithm>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <QColor>
#include <QEvent>
#include <QImage>
#include <QResizeEvent>
#include <QSize>
#include <QString>
#include <QTimer>
#include <QWidget>
#include <Qt>

#include "QtRocket/document/DecalImage.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/figure3d/ColorSpace.h"
#include "QtRocket/figure3d/FramePlan.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/TextureSource.h"
#include "QtRocket/figure3d/Vector4f.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/View3DFrame.h"
#include "QtRocket/gui/util/View3DSurfaceHost.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/MathUtil.h"
#include "figure3d/Figure3DMaterialSupport.h"

namespace QtRocket::Gui::Test
{

namespace
{

/// @p value (0 to 1) as an 8-bit channel: times 255, rounded as Java's Math.round(), clamped.
[[nodiscard]] int channelOf(float value) noexcept
{
    const std::int64_t rounded = MathUtil::javaRound(static_cast<double>(value) * 255.0);
    return static_cast<int>(std::clamp<std::int64_t>(rounded, 0, 255));
}

/// The colour the view shows for the background @p linear (linear light): its red, green and blue
/// back to sRGB.
[[nodiscard]] QColor shownColourOf(const Vector4f& linear)
{
    return {channelOf(ColorSpace::linearChannelToSrgb(linear.x)),
            channelOf(ColorSpace::linearChannelToSrgb(linear.y)),
            channelOf(ColorSpace::linearChannelToSrgb(linear.z)), channelOf(linear.w)};
}

}  // namespace

HeadlessView3DSurface::HeadlessView3DSurface(View3DSurfaceHost& host, QWidget* parent)
  : QWidget(parent),
    m_host(&host),
    m_textureLoadCheck([this](const TextureSource& source) { return loads(source); }),
    m_unfinishedMaterials(m_textureLoadCheck)
{
    setObjectName(QStringLiteral("headlessView3DSurface"));
    setFocusPolicy(Qt::StrongFocus);
}

HeadlessView3DSurface::~HeadlessView3DSurface() = default;

void HeadlessView3DSurface::requestFrame()
{
    ++m_frameRequests;
    if (m_framePending || m_failed)
    {
        return;
    }
    m_framePending = true;
    QTimer::singleShot(0, this, [this] { renderFrame(); });
}

void HeadlessView3DSurface::failAtNextFrame(const QString& reason)
{
    m_failure = reason;
    requestFrame();
}

void HeadlessView3DSurface::renderFrame()
{
    m_framePending = false;
    if (m_failed)
    {
        return;
    }
    std::optional<View3DFrame> frame = m_host->frame(*this);
    if (!frame.has_value())
    {
        return;
    }
    if (m_failure.has_value())
    {
        // As an OpenGL surface whose initialization or paint failed: told once, from this
        // zero-time timer, never from a paint.
        m_failed = true;
        m_host->surfaceFailed(*this, *m_failure);
        return;
    }
    m_lastFrame.emplace(record(*frame));
    ++m_frameCount;
}

HeadlessView3DSurface::RecordedFrame HeadlessView3DSurface::record(const View3DFrame& frame)
{
    return RecordedFrame{
        .plan         = FramePlan::create(frame.objects, *frame.selection, *frame.configuration,
                                          frame.frame, *frame.preferences, m_unfinishedMaterials),
        .objects      = std::vector<SceneObject>(frame.objects.begin(), frame.objects.end()),
        .carets       = frame.carets,
        .drawCarets   = frame.drawCarets,
        .displayScale = frame.displayScale,
    };
}

Result<QImage> HeadlessView3DSurface::captureFrame()
{
    ++m_captureRequests;
    if (m_failed)
    {
        return QtRocket::fail(ErrorCode::UNKNOWN, "the headless 3D surface failed");
    }
    const std::optional<View3DFrame> frame = m_host->frame(*this);
    if (!frame.has_value())
    {
        return QtRocket::fail(ErrorCode::UNKNOWN, "the 3D view draws no frame now");
    }
    if (m_captureFailure.has_value())
    {
        return QtRocket::fail(ErrorCode::UNKNOWN, QtStrings::toUtf8(*m_captureFailure));
    }
    m_lastCapture.emplace(record(*frame));
    QImage image(frame->frame.framebufferWidth, frame->frame.framebufferHeight,
                 QImage::Format_ARGB32);
    image.setDevicePixelRatio(1.0);
    image.fill(shownColourOf(frame->frame.background));
    return image;
}

bool HeadlessView3DSurface::event(QEvent* event)
{
    const bool handled = QWidget::event(event);
    if (event->type() == QEvent::DevicePixelRatioChange)
    {
        m_host->surfaceResized(*this, size(), size() * devicePixelRatio());
    }
    return handled;
}

void HeadlessView3DSurface::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    m_host->surfaceResized(*this, size(), size() * devicePixelRatio());
}

bool HeadlessView3DSurface::loads(const TextureSource& source)
{
    // The figure3d-materials rule, memoized per image: a built-in image is never the document's
    // (the rule loads it whatever the document holds); a design image is looked up again, and
    // read again only when the document gives another image object for its name.
    if (m_lookupFailure.has_value())
    {
        bug(*m_lookupFailure);
    }
    std::shared_ptr<DecalImage> image;
    if (source.kind == TextureSource::Kind::DOCUMENT_IMAGE)
    {
        image = m_host->document().findDecalImage(source.name);
    }
    const std::pair<int, std::string> key{static_cast<int>(source.kind), source.name};
    if (const auto found = m_lookups.find(key);
        found != m_lookups.end() && found->second.image == image)
    {
        return found->second.loads;
    }
    if (image != nullptr)
    {
        ++m_textureReads;
    }
    const bool answer = QtRocket::Test::documentTextureLoadCheck(m_host->document())(source);
    m_lookups[key]    = LookupEntry{.image = std::move(image), .loads = answer};
    return answer;
}

}  // namespace QtRocket::Gui::Test

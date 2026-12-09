#pragma once

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <QImage>
#include <QString>
#include <QWidget>

#include "QtRocket/figure3d/FramePlan.h"
#include "QtRocket/figure3d/Material3DFactory.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/UnfinishedMaterialCache.h"
#include "QtRocket/gui/util/View3DFrame.h"
#include "QtRocket/gui/util/View3DSurface.h"
#include "QtRocket/util/Error.h"

class QEvent;
class QResizeEvent;

namespace QtRocket
{
class DecalImage;
struct TextureSource;
}  // namespace QtRocket

namespace QtRocket::Gui
{
class View3DSurfaceHost;
}  // namespace QtRocket::Gui

namespace QtRocket::Gui::Test
{

/// The surface of the tests' 3D backend (HeadlessView3DBackend::makeSurface()): a plain QWidget
/// with util/View3DSurface's contract and a recording renderer instead of OpenGL, so that a GUI
/// test sees what a window's 3D view would draw without an OpenGL widget or context (no GUI test
/// makes one: the offscreen platform has no OpenGL on macOS and Windows).
///
/// The renderer: at the next turn of the event loop after a frame request (a zero-time QTimer with
/// the surface as its context; the requests made before it make one frame), whether the widget is
/// shown or not (a hidden widget gets no paint event: the recorder does not wait for one), and only
/// while its host renders (View3DSurfaceHost::frame() gives a frame), it makes the frame's plan as
/// the application's renderer makes it (FramePlan::create() of the frame's objects, selection,
/// configuration, frame state and preferences, with the surface's own UnfinishedMaterialCache over
/// its texture lookup) and keeps it with a copy of the objects it was made from (FramePlan's rule:
/// a holder of a plan keeps its objects and pairs them by id), the frame's carets and display
/// scale, and counts the frames (lastFrame(), frameCount()). Milestone 6 run 4's exit E2 compares
/// the recorded plans with the figure3d-materials pins.
///
/// The texture lookup (textureLoadCheck()): the rule of the figure3d-materials pins
/// (tests/core/figure3d/Figure3DMaterialSupport.h's documentTextureLoadCheck() of the host's
/// document: a built-in image loads; a design image loads when the document has it and its bytes
/// read, at least one), memoized per image (its source and the DecalImage the document gives for
/// it: a design image's bytes are read once per image object, textureReads() counts the reads).
///
/// It tells the host its sizes at every resize and every change of its device pixel ratio
/// (QEvent::DevicePixelRatioChange; View3DSurfaceHost::surfaceResized(): the widget's size and
/// that size times its devicePixelRatio()) and fails on request (failAtNextFrame(): the next frame
/// reports the failure to the host instead, once, and the surface draws nothing more), as an
/// OpenGL surface whose context, shader or framebuffer fails. Its texture lookup can be broken on
/// request too (breakTextureLookups(): a programming error, which fails the host's scene).
///
/// Its capture (captureFrame(), Milestone 6 run 4, part V3) draws no scene: it records the host's
/// frame of the moment as the renderer records one (lastCapture(), captureRequests(): kept apart
/// from the frames of the paints) and gives an image of the frame's framebuffer size filled with
/// the frame's background as the view shows it (sRGB), so that a test checks the capture's size,
/// validity and composition without pixels of a scene; it fails as an OpenGL surface's capture
/// does (no frame now, the surface failed) and on request (failCaptures()).
class HeadlessView3DSurface final : public QWidget, public View3DSurface
{
public:
    /// What the renderer kept of a frame.
    struct RecordedFrame
    {
        /// The frame's plan.
        FramePlan plan;
        /// The objects it was made from (a copy, in the scene's order).
        std::vector<SceneObject> objects;
        /// The frame's carets and whether they show.
        View3DFrame::Carets carets;
        bool                drawCarets{true};
        /// The frame's display scale.
        float displayScale{1.0F};
    };

    /// A surface of @p host, a child of @p parent (the host's widget, which outlives it), with
    /// Qt::StrongFocus.
    HeadlessView3DSurface(View3DSurfaceHost& host, QWidget* parent);
    ~HeadlessView3DSurface() override;
    HeadlessView3DSurface(const HeadlessView3DSurface&)            = delete;
    HeadlessView3DSurface& operator=(const HeadlessView3DSurface&) = delete;
    HeadlessView3DSurface(HeadlessView3DSurface&&)                 = delete;
    HeadlessView3DSurface& operator=(HeadlessView3DSurface&&)      = delete;

    [[nodiscard]] QWidget& widget() noexcept override { return *this; }
    /// A frame at the next turn of the event loop (the class comment).
    void                                                     requestFrame() override;
    [[nodiscard]] const Material3DFactory::TextureLoadCheck& textureLoadCheck()
        const noexcept override
    {
        return m_textureLoadCheck;
    }
    /// The capture (the class comment): an image of the host's frame's framebuffer size, every
    /// pixel the frame's background in sRGB (ColorSpace::linearChannelToSrgb() of its red, green
    /// and blue, times 255, rounded as Java's Math.round(); its alpha times 255, rounded), in
    /// Format_ARGB32 at a device pixel ratio of 1, with the frame recorded (lastCapture()). Fails
    /// (the request counted all the same) when the surface failed, when the host gives no frame
    /// (it does not render or has no scene), and while failCaptures() says so.
    [[nodiscard]] Result<QImage> captureFrame() override;

    /// How many frames were asked for (requestFrame() calls).
    [[nodiscard]] int frameRequests() const noexcept { return m_frameRequests; }
    /// How many frames were recorded.
    [[nodiscard]] int frameCount() const noexcept { return m_frameCount; }
    /// The last frame recorded, or null before the first.
    [[nodiscard]] const RecordedFrame* lastFrame() const noexcept
    {
        return m_lastFrame ? &*m_lastFrame : nullptr;
    }
    /// How many times the texture lookup read a design image's bytes (its memo's misses).
    [[nodiscard]] int textureReads() const noexcept { return m_textureReads; }

    /// How many captures were asked for (captureFrame() calls, failed ones included).
    [[nodiscard]] int captureRequests() const noexcept { return m_captureRequests; }
    /// The frame of the last capture made, or null before the first.
    [[nodiscard]] const RecordedFrame* lastCapture() const noexcept
    {
        return m_lastCapture ? &*m_lastCapture : nullptr;
    }
    /// From now on every capture fails with @p reason (an OpenGL surface whose capture framebuffer
    /// cannot be made); nullopt: captures work again. The frames are not affected.
    void failCaptures(std::optional<QString> reason) { m_captureFailure = std::move(reason); }

    /// The next frame (asked for now) fails instead: the host is told, once, with @p reason, and
    /// the surface draws nothing more.
    void failAtNextFrame(const QString& reason);
    /// Whether the surface failed (it told its host).
    [[nodiscard]] bool hasFailed() const noexcept { return m_failed; }

    /// From now on, the texture lookup throws a BugError of @p message instead of answering (a
    /// programming error of a texture cache, which fails the scene the host makes with it).
    void breakTextureLookups(const std::string& message) { m_lookupFailure = message; }

protected:
    /// A change of the device pixel ratio (QEvent::DevicePixelRatioChange, which resizes no
    /// widget): the host is told the sizes, as at a resize.
    bool event(QEvent* event) override;
    /// The host is told the new sizes.
    void resizeEvent(QResizeEvent* event) override;

private:
    /// What the lookup found for an image.
    struct LookupEntry
    {
        /// The document's image for the source (null for a built-in one).
        std::shared_ptr<DecalImage> image;
        bool                        loads{false};
    };

    /// The zero-time timer's frame: the failure, or the recording.
    void renderFrame();
    /// What the renderer keeps of @p frame (its plan made, its objects copied).
    [[nodiscard]] RecordedFrame record(const View3DFrame& frame);
    /// The texture lookup's answer for @p source (the class comment).
    [[nodiscard]] bool loads(const TextureSource& source);

    View3DSurfaceHost* m_host;
    /// The lookup's memo, by the source's kind and name.
    std::map<std::pair<int, std::string>, LookupEntry> m_lookups;
    int                                                m_textureReads{0};
    /// Made before the cache, which keeps a copy of it.
    Material3DFactory::TextureLoadCheck m_textureLoadCheck;
    UnfinishedMaterialCache             m_unfinishedMaterials;
    std::optional<RecordedFrame>        m_lastFrame;
    std::optional<RecordedFrame>        m_lastCapture;
    int                                 m_captureRequests{0};
    std::optional<QString>              m_captureFailure;
    int                                 m_frameRequests{0};
    int                                 m_frameCount{0};
    bool                                m_framePending{false};
    std::optional<QString>              m_failure;
    bool                                m_failed{false};
    /// breakTextureLookups()'s message.
    std::optional<std::string> m_lookupFailure;
};

}  // namespace QtRocket::Gui::Test

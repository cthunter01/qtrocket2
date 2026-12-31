#pragma once

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <QAbstractListModel>
#include <QImage>
#include <QModelIndex>
#include <QObject>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QtContainerFwd>

#include "QtRocket/document/events/DocumentChangeEvent.h"
#include "QtRocket/gui/binding/AppearanceEditing.h"
#include "QtRocket/gui/binding/BindingContext.h"
#include "QtRocket/util/Signal.h"

namespace QtRocket
{
class DecalImage;
class OpenRocketDocument;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class ObjectSelection;

/// The items of the Appearance tab's texture combo box, one section's (OpenRocket's DecalModel,
/// swing gui/adaptors/DecalModel.java, a ComboBoxModel over the section's AppearanceBuilder):
/// "<none>" (DecalModel.lbl.select) first, then the document's decal images (OpenRocketDocument::
/// getDecalList(), by name), each shown by its name ("decals/BodyStripe.png").
///
/// The selected item (Java: getSelectedItem()) is the section's image, the image of the main
/// component's builder of the side (AppearanceEditing::builder(side).getImage()), when the
/// document lists an image of that name, else "<none>": also for a builder that still names an
/// image the document no longer lists (the other section's builder after Delete, as in Java).
/// Choosing an item (choose(), Java's setSelectedItem()) sets the section's image on every selected
/// component (AppearanceEditing::setImage(): "<none>" is no image), also when it is the selected
/// item already: the texture combo box chooses on every choice of the user's, as Java's
/// TextureComboBox writes a re-chosen item again (TextureComboBox.handleSelectionChange()).
///
/// The model is made over the AppearanceEditing of the tab through an ObjectSelection of it
/// (ObjectSelection::make<AppearanceEditing>(), the selection the tab's bindings are made over),
/// for the side @p side. It follows the document and the model:
/// - on every documentChanged() (Java's document listener, which clears the caches) and every
///   change the selection tells of (Phase::NOTIFY: an event of the rocket, an edit of the model;
///   Java: the builder's change listener calls refresh()) it reads the document's decal list again;
///   when the list differs from the one it shows it resets itself (beginResetModel()), and when the
///   list or the selected item changed it emits selectionChanged(). So an image Select file, Create
///   texture or the decal editor registers, an image Delete removes, and the images an undo or a
///   paste brings or takes away show at once (Java's list is a copy that only refresh() renews,
///   which the builder's change listener calls after each edit);
/// - once the selection is invalid (the tab's model ended: its dialog closed, its main component
///   gone) the selected item stays what it was and choose() does nothing.
///
/// The preview of an item (previewData(), Java's getPreviewData()), for the hover preview
/// (DecalPreviewPopup):
/// - "<none>": the placeholder DecalModel.preview.noneSelected, "No texture applied (solid color
///   only)", without image or uses;
/// - an image: its name; its picture scaled to fit kPreviewMaxSize x kPreviewMaxSize, never
///   enlarged (previewSize()), or none when its bytes cannot be read or are no image Qt reads;
///   and its uses: for every component of the rocket in tree order (the Rocket first), "<the
///   component's name> (outside)" (DecalModel.preview.componentOutside) when its appearance has
///   a decal of the image, then "<its name> (inside)" (.componentInside) when its inside
///   appearance has one.
///   OpenRocket bug 100: DecalModel.formatComponentLabel() calls Translator.get(base, text) with
///   the name, which looks up the key "DecalModel.preview.componentOutside.<name>" (or
///   ".componentInside."), finds none and gives the name back (probe: "== inside usage", "==
///   texts"), so OpenRocket shows the name alone and never the texts of messages.properties "{0}
///   (outside)" and "{0} (inside)" it means (the user's decision of 2026-11-29: QtRocket shows
///   them).
/// Both are cached by image until the next change of the document or refresh() (Java's caches).
/// What Java gives is printed by tools/openrocket-probes/decal-model.
///
/// Deviations from OpenRocket:
/// - An image whose bytes cannot be read (a decal file or a file that has gone) shows no picture
///   ("Preview not available"), as one Qt cannot read shows none, and an SVG
///   (util/DesignImageReader; Java's ImageIO reads none either). Java reports the
///   DecalNotFoundException or IOException to the application's exception handler, which opens its
///   error dialog, from the pointer's hover; and as it does not cache a missing picture
///   (computeIfAbsent() keeps no null), it does so again on every move of the pointer over the item
///   (probe: "== registered files", "errors reported"). An OpenRocket bug found while porting: the
///   window cannot be used while the pointer rests there. A picture that cannot be read is cached
///   like any other.
/// - Java's placeholder for no item at all (DecalModel.preview.placeholder, "Hover over a
///   texture to preview it", getPreviewData(null)) has no caller that gives null: not ported.
/// - The list follows the document's changes itself (see above).
///
/// GUI thread only. The document must outlive the model.
class DecalListModel final : public QAbstractListModel
{
    Q_OBJECT

public:
    using Side = AppearanceEditing::Side;

    /// The largest width and height of a preview's picture (Java: PREVIEW_MAX_SIZE).
    static constexpr int kPreviewMaxSize = 140;

    /// What the hover preview shows of an item (Java: DecalModel.DecalPreviewData).
    struct PreviewData
    {
        /// The image's name, or the placeholder's text.
        QString title;
        /// "<none>": the title alone, no picture and no uses.
        bool placeholder = false;
        /// The picture, scaled (previewSize()); a null image when it cannot be read.
        QImage image;
        /// The uses, "<name> (outside)" of each component using the image outside, then "<name>
        /// (inside)" of the one using it inside, in tree order (a component using it on both sides
        /// twice).
        QStringList usage;
    };

    /// The items of the section @p side of the Appearance tab whose model @p editing (an
    /// ObjectSelection made with make<AppearanceEditing>()) edits the components of @p document's
    /// rocket.
    /// @throws BugError when @p editing is null, invalid or of another class, or for Side::INSIDE
    ///         when the model has no inside section (AppearanceEditing::hasInside())
    DecalListModel(OpenRocketDocument& document, std::shared_ptr<ObjectSelection> editing,
                   Side side, QObject* parent);
    ~DecalListModel() override;
    DecalListModel(const DecalListModel&)            = delete;
    DecalListModel& operator=(const DecalListModel&) = delete;
    DecalListModel(DecalListModel&&)                 = delete;
    DecalListModel& operator=(DecalListModel&&)      = delete;

    /// The text of the first item, "<none>" (DecalModel.lbl.select).
    [[nodiscard]] static QString noneText();

    /// The size of the preview of a picture of @p source's size (Java: DecalModel.scaleImage()):
    /// scaled by the factor that fits it into kPreviewMaxSize x kPreviewMaxSize, at most 1, each
    /// side rounded (Math.round) and at least 1.
    [[nodiscard]] static QSize previewSize(const QSize& source);

    [[nodiscard]] OpenRocketDocument& document() const noexcept { return *m_document; }
    [[nodiscard]] const std::shared_ptr<ObjectSelection>& editing() const noexcept
    {
        return m_editing;
    }
    [[nodiscard]] Side side() const noexcept { return m_side; }

    /// Whether the tab's model can still be written (the selection is valid).
    [[nodiscard]] bool isValid() const noexcept;

    [[nodiscard]] int      rowCount(const QModelIndex& parent = QModelIndex()) const override;
    [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override;

    /// The images the items after "<none>" show, in their order.
    [[nodiscard]] const std::vector<std::shared_ptr<DecalImage>>& images() const noexcept
    {
        return m_images;
    }

    /// The image of the item @p row; null for "<none>" (row 0).
    /// @throws BugError when @p row is not an item's
    [[nodiscard]] std::shared_ptr<DecalImage> imageAt(int row) const;

    /// The item of the selected image (see the class comment): 0 for "<none>".
    [[nodiscard]] int selectedRow() const;

    /// The selected image, or null for "<none>" (Java: getActiveDecal()): what Delete removes.
    [[nodiscard]] std::shared_ptr<DecalImage> activeDecal() const;

    /// Chooses the item @p row (Java: setSelectedItem()): its image, or no image for "<none>", set
    /// on every selected component (see the class comment). False, with nothing done, once the
    /// selection is invalid.
    /// @throws BugError when @p row is not an item's
    bool choose(int row);

    /// Java's setSelectedItem() of any image: @p image, the name of a decal image of the document
    /// (nullopt for none), set on every selected component as choose() sets an item's; for Select
    /// file, which registers the image first. False, with nothing done, once the selection is
    /// invalid.
    bool chooseImage(const std::optional<std::string>& image);

    /// Java's deleteDecal(@p image): removes the image from the document
    /// (OpenRocketDocument::removeDecal(), which takes it off every component), then chooses
    /// "<none>" and reads the list again; true when the document removed it.
    bool deleteDecal(const DecalImage& image);

    /// Reads the document's decal list again and forgets the cached previews (Java: refresh()).
    void refresh();

    /// What the hover preview shows of the item @p row (see the class comment).
    /// @throws BugError when @p row is not an item's
    [[nodiscard]] PreviewData previewData(int row) const;

Q_SIGNALS:
    /// The list or the selected item changed (see the class comment): the combo box shows
    /// selectedRow() again.
    void selectionChanged();

private:
    /// What the preview cache keeps of an image: its scaled picture, null when unreadable.
    using PreviewCache = std::map<std::string, QImage, std::less<>>;
    using UsageCache   = std::map<std::string, QStringList, std::less<>>;

    /// The row of the image named @p name in the list, or 0 for none.
    [[nodiscard]] int rowOfImage(const std::optional<std::string>& name) const;
    /// Reads the document's list; resets the model when it differs. True when it did.
    bool readList();
    /// Reads the list and the selected item, emitting selectionChanged() when either changed.
    void sync();
    void clearCaches() noexcept;
    void documentChanged(const DocumentChangeEvent& event);
    void editingChanged(BindingContext::Phase phase);

    [[nodiscard]] static QImage loadPreview(const DecalImage& image);
    [[nodiscard]] QStringList   usageOf(const DecalImage& image) const;

    OpenRocketDocument*                      m_document;
    std::shared_ptr<ObjectSelection>         m_editing;
    Side                                     m_side;
    std::vector<std::shared_ptr<DecalImage>> m_images;
    /// The selected item as last read while the selection was valid.
    int                                                  m_selectedRow{0};
    mutable PreviewCache                                 m_previewCache;
    mutable UsageCache                                   m_usageCache;
    Signal<const DocumentChangeEvent&>::ScopedConnection m_documentConnection;
    BindingContext::PhaseSignal::ScopedConnection        m_editingConnection;
};

}  // namespace QtRocket::Gui

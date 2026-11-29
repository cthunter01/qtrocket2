#include "QtRocket/gui/widgets/DecalListModel.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <initializer_list>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <QAbstractListModel>
#include <QByteArray>
#include <QImage>
#include <QModelIndex>
#include <QObject>
#include <QPointer>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <Qt>
#include <QtTypes>

#include "QtRocket/document/DecalImage.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/events/DocumentChangeEvent.h"
#include "QtRocket/gui/binding/AppearanceEditing.h"
#include "QtRocket/gui/binding/BindingContext.h"
#include "QtRocket/gui/binding/ObjectSelection.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/rocket/Appearance.h"
#include "QtRocket/rocket/Decal.h"
#include "QtRocket/rocket/InsideColorComponent.h"
#include "QtRocket/rocket/InsideColorComponentHandler.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Signal.h"

namespace QtRocket::Gui
{

namespace
{

/// Whether @p appearance has a decal of the image named @p name (Java: usesOutsideDecal() and
/// usesInsideDecal(), which compare the image objects; a name means one image here).
[[nodiscard]] bool hasDecalOf(const std::optional<Appearance>& appearance, const std::string& name)
{
    if (!appearance.has_value())
    {
        return false;
    }
    const std::optional<Decal>& texture = appearance->getTexture();
    return texture.has_value() && texture->getImageName() == name;
}

/// Whether @p component is an InsideColorComponent whose inside appearance has a decal of the image
/// named @p name.
[[nodiscard]] bool hasInsideDecalOf(const RocketComponent& component, const std::string& name)
{
    const auto* inside = dynamic_cast<const InsideColorComponent*>(&component);
    return inside != nullptr &&
           hasDecalOf(inside->getInsideColorComponentHandler().getInsideAppearance(), name);
}

/// The bytes of @p bytes as a QByteArray (std::byte and char have the same representation).
[[nodiscard]] QByteArray toByteArray(const std::vector<std::byte>& bytes)
{
    QByteArray data(static_cast<qsizetype>(bytes.size()), '\0');
    if (!bytes.empty())
    {
        std::memcpy(data.data(), bytes.data(), bytes.size());
    }
    return data;
}

/// @p source scaled to its preview's size (DecalListModel::previewSize()), or @p source itself
/// when that is its size.
[[nodiscard]] QImage scaledForPreview(const QImage& source)
{
    const QSize size = DecalListModel::previewSize(source.size());
    if (size == source.size())
    {
        return source;
    }
    // Java: Image.getScaledInstance(SCALE_SMOOTH), which averages the area.
    return source.scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
}

}  // namespace

DecalListModel::DecalListModel(OpenRocketDocument&              document,
                               std::shared_ptr<ObjectSelection> editing, Side side, QObject* parent)
  : QAbstractListModel(parent), m_document(&document), m_editing(std::move(editing)), m_side(side)
{
    QTROCKET_ASSERT(m_editing != nullptr && m_editing->isValid());
    QTROCKET_ASSERT(m_editing->holds<AppearanceEditing>());
    QTROCKET_ASSERT(side == Side::OUTSIDE || m_editing->getObject<AppearanceEditing>().hasInside());
    m_images = m_document->getDecalList();
    m_selectedRow =
        rowOfImage(m_editing->getObject<AppearanceEditing>().builder(m_side).getImage());
    m_documentConnection =
        Signal<const DocumentChangeEvent&>::ScopedConnection(m_document->documentChanged().connect(
            [this](const DocumentChangeEvent& event) { documentChanged(event); }));
    m_editingConnection = BindingContext::PhaseSignal::ScopedConnection(
        m_editing->addListener([this](BindingContext::Phase phase) { editingChanged(phase); }));
}

DecalListModel::~DecalListModel() = default;

QString DecalListModel::noneText()
{
    //: DecalModel.lbl.select
    return tr("<none>");
}

QSize DecalListModel::previewSize(const QSize& source)
{
    QTROCKET_ASSERT(source.width() > 0 && source.height() > 0);
    // Java: Math.min(max / width, max / height), at most 1; Math.max(1, Math.round(side * scale)).
    const double scale  = std::min({static_cast<double>(kPreviewMaxSize) / source.width(),
                                    static_cast<double>(kPreviewMaxSize) / source.height(), 1.0});
    const auto   scaled = [scale](int length) {
        return std::max(1, static_cast<int>(std::lround(length * scale)));
    };
    return {scaled(source.width()), scaled(source.height())};
}

bool DecalListModel::isValid() const noexcept
{
    return m_editing->isValid();
}

int DecalListModel::rowCount(const QModelIndex& parent) const
{
    if (parent.isValid())
    {
        return 0;
    }
    return static_cast<int>(m_images.size()) + 1;
}

QVariant DecalListModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.parent().isValid() || index.column() != 0 || index.row() < 0 ||
        index.row() >= rowCount())
    {
        return {};
    }
    if (role != Qt::DisplayRole && role != Qt::EditRole)
    {
        return {};
    }
    if (index.row() == 0)
    {
        return noneText();
    }
    return QtStrings::fromUtf8(m_images.at(static_cast<std::size_t>(index.row() - 1))->getName());
}

std::shared_ptr<DecalImage> DecalListModel::imageAt(int row) const
{
    QTROCKET_ASSERT(row >= 0 && row < rowCount());
    if (row == 0)
    {
        return nullptr;
    }
    return m_images.at(static_cast<std::size_t>(row - 1));
}

int DecalListModel::selectedRow() const
{
    if (!m_editing->isValid())
    {
        return m_selectedRow;
    }
    return rowOfImage(m_editing->getObject<AppearanceEditing>().builder(m_side).getImage());
}

std::shared_ptr<DecalImage> DecalListModel::activeDecal() const
{
    return imageAt(selectedRow());
}

bool DecalListModel::choose(int row)
{
    QTROCKET_ASSERT(row >= 0 && row < rowCount());
    std::optional<std::string> image;
    if (row > 0)
    {
        image = m_images.at(static_cast<std::size_t>(row - 1))->getName();
    }
    return chooseImage(image);
}

bool DecalListModel::chooseImage(const std::optional<std::string>& image)
{
    // Held here: a listener of the edit's event may destroy this model.
    const std::shared_ptr<ObjectSelection> editing = m_editing;
    if (!editing->isValid())
    {
        return false;
    }
    const Side side = m_side;
    editing->apply<AppearanceEditing>(
        [side, &image](AppearanceEditing& model) { model.setImage(side, image); });
    return true;
}

bool DecalListModel::deleteDecal(const DecalImage& image)
{
    const QPointer<DecalListModel> alive(this);
    const bool                     removed = m_document->removeDecal(&image);
    if (removed && !alive.isNull())
    {
        static_cast<void>(choose(0));
        if (!alive.isNull())
        {
            refresh();
        }
    }
    return removed;
}

void DecalListModel::refresh()
{
    clearCaches();
    sync();
}

DecalListModel::PreviewData DecalListModel::previewData(int row) const
{
    QTROCKET_ASSERT(row >= 0 && row < rowCount());
    PreviewData preview;
    if (row == 0)
    {
        //: DecalModel.preview.noneSelected
        preview.title       = tr("No texture applied (solid color only)");
        preview.placeholder = true;
        return preview;
    }
    const DecalImage&  image   = *m_images.at(static_cast<std::size_t>(row - 1));
    const std::string& name    = image.getName();
    auto               picture = m_previewCache.find(name);
    if (picture == m_previewCache.end())
    {
        picture = m_previewCache.emplace(name, loadPreview(image)).first;
    }
    auto usage = m_usageCache.find(name);
    if (usage == m_usageCache.end())
    {
        usage = m_usageCache.emplace(name, usageOf(image)).first;
    }
    preview.title = QtStrings::fromUtf8(name);
    preview.image = picture->second;
    preview.usage = usage->second;
    return preview;
}

int DecalListModel::rowOfImage(const std::optional<std::string>& name) const
{
    if (!name.has_value())
    {
        return 0;
    }
    // Java: document.getDecalList().contains(decal), a TreeSet ordered by the names.
    for (std::size_t i = 0; i < m_images.size(); ++i)
    {
        if (m_images[i]->getName() == *name)
        {
            return static_cast<int>(i) + 1;
        }
    }
    return 0;
}

bool DecalListModel::readList()
{
    std::vector<std::shared_ptr<DecalImage>> images = m_document->getDecalList();
    if (images == m_images)
    {
        return false;
    }
    beginResetModel();
    m_images = std::move(images);
    endResetModel();
    return true;
}

void DecalListModel::sync()
{
    const bool reset = readList();
    const int  row   = selectedRow();
    if (reset || row != m_selectedRow)
    {
        m_selectedRow = row;
        Q_EMIT selectionChanged();
    }
}

void DecalListModel::clearCaches() noexcept
{
    m_previewCache.clear();
    m_usageCache.clear();
}

void DecalListModel::documentChanged(const DocumentChangeEvent& /*event*/)
{
    // Java: every change of the document clears the caches; here the list is read again too.
    clearCaches();
    sync();
}

void DecalListModel::editingChanged(BindingContext::Phase phase)
{
    if (phase == BindingContext::Phase::NOTIFY)
    {
        sync();
    }
}

QImage DecalListModel::loadPreview(const DecalImage& image)
{
    // Java: ImageIO.read() of the bytes, scaled; no picture when the bytes cannot be read (see the
    // deviations: Java then reports the error) or are no image.
    const Result<std::vector<std::byte>> bytes = image.getBytes();
    if (!bytes.has_value())
    {
        return {};
    }
    const QImage source = QImage::fromData(toByteArray(*bytes));
    if (source.isNull() || source.width() <= 0 || source.height() <= 0)
    {
        return {};
    }
    return scaledForPreview(source);
}

QStringList DecalListModel::usageOf(const DecalImage& image) const
{
    // Java: buildUsageList(), every component of the rocket in its iterator's order (pre-order,
    // the Rocket first), the outside's use before the inside's.
    const std::string& name = image.getName();
    QStringList        usage;
    const Rocket&      rocket = m_document->getRocket();
    rocket.forEach([&usage, &name](const RocketComponent& component) {
        if (hasDecalOf(component.getAppearance(), name))
        {
            usage.append(usageLine(component.getName(), false));
        }
        if (hasInsideDecalOf(component, name))
        {
            usage.append(usageLine(component.getName(), true));
        }
    });
    return usage;
}

QString DecalListModel::usageLine(const std::string& componentName, bool inside)
{
    // Java: getName(), or getComponentName() for an empty name, which getName() gives here.
    // OpenRocket bug found while porting (see the class comment): Java shows the name alone.
    const QString name = QtStrings::fromUtf8(componentName);
    if (inside)
    {
        //: DecalModel.preview.componentInside
        return tr("%1 (inside)").arg(name);
    }
    //: DecalModel.preview.componentOutside
    return tr("%1 (outside)").arg(name);
}

}  // namespace QtRocket::Gui

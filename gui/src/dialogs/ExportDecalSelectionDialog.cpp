#include "QtRocket/gui/dialogs/ExportDecalSelectionDialog.h"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <initializer_list>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include <QAbstractItemView>
#include <QChar>
#include <QDialog>
#include <QEvent>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QImage>
#include <QLabel>
#include <QLayout>
#include <QList>
#include <QListWidget>
#include <QListWidgetItem>
#include <QModelIndex>
#include <QMouseEvent>
#include <QPixmap>
#include <QPushButton>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QVBoxLayout>
#include <QWidget>
#include <Qt>
#include <QtTypes>

#include "QtRocket/document/DecalImage.h"
#include "QtRocket/gui/dialogs/ModalDialog.h"
#include "QtRocket/gui/util/DesignImageReader.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/PressedIndex.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket::Gui
{

namespace
{

/// Whether @p c separates the parts of a path, as Java's File reads it: '/', and the platform's
/// own separator ('\\' on Windows).
[[nodiscard]] bool isSeparator(QChar c) noexcept
{
    return c == QChar(u'/') ||
           c == QChar(static_cast<char16_t>(std::filesystem::path::preferred_separator));
}

/// Makes @p button a plain button that Return does not press (the dialog has no default button).
void makePlain(QPushButton& button)
{
    button.setAutoDefault(false);
    button.setDefault(false);
}

/// The image of @p decal's bytes as Qt reads it (Java: ImageIO.read(decal.getBytes())); a null
/// image when its bytes cannot be read (a missing source, an I/O error), are no image or are an SVG
/// (DesignImageReader).
[[nodiscard]] QImage imageOf(const DecalImage& decal)
{
    const Result<std::vector<std::byte>> bytes = decal.getBytes();
    if (!bytes.has_value())
    {
        return {};
    }
    return DesignImageReader(*bytes).read().value_or(QImage());
}

}  // namespace

ExportDecalSelectionDialog::ExportDecalSelectionDialog(
    std::vector<std::shared_ptr<DecalImage>> decals, UserPrompts& prompts, QWidget* parent)
  : QDialog(parent),
    m_decals(std::move(decals)),
    // Java: every decal ticked, in the list's order.
    m_selected(m_decals),
    m_prompts(&prompts),
    //: ExportDecalSelectionDialog.instructions
    m_instructions(makeChild<QLabel>(this, tr("Choose which decals to export and click OK."))),
    m_list(makeChild<QListWidget>(this)),
    //: ExportDecalSelectionDialog.preview.title
    m_previewPanel(makeChild<QGroupBox>(this, tr("Preview"))),
    m_preview(makeChild<QLabel>(m_previewPanel)),
    //: ExportDecalSelectionDialog.button.selectAll
    m_selectAll(makeChild<QPushButton>(this, tr("Select all"))),
    //: ExportDecalSelectionDialog.button.selectNone
    m_selectNone(makeChild<QPushButton>(this, tr("Select none"))),
    //: dlg.but.ok
    m_ok(makeChild<QPushButton>(this, tr("OK"))),
    //: dlg.but.cancel
    m_cancel(makeChild<QPushButton>(this, tr("Cancel")))
{
    for (const std::shared_ptr<DecalImage>& decal : m_decals)
    {
        QTROCKET_ASSERT(decal != nullptr);
        QTROCKET_ASSERT(std::ranges::count(m_decals, decal) == 1);
    }
    setObjectName(QStringLiteral("exportDecalSelectionDialog"));
    //: ExportDecalSelectionDialog.title
    setWindowTitle(tr("Select decals"));
    setWindowModality(Qt::ApplicationModal);

    // BorderLayout(10, 10) inside an empty border of 10: the instructions (NORTH), the list and
    // the preview (CENTER), the buttons (SOUTH). pack() and setResizable(false): the size of the
    // content, fixed.
    auto* content = makeChild<QVBoxLayout>(this);
    content->setContentsMargins(kGap, kGap, kGap, kGap);
    content->setSpacing(kGap);
    content->setSizeConstraint(QLayout::SetFixedSize);
    m_instructions->setObjectName(QStringLiteral("instructionsLabel"));
    content->addWidget(m_instructions);

    // The list, then the preview "gapleft 10" (MigLayout "insets 0", "[grow,fill][pref!]").
    auto* centerPanel = makeChild<QWidget>(this);
    centerPanel->setObjectName(QStringLiteral("centerPanel"));
    auto* center = makeChild<QHBoxLayout>(centerPanel);
    center->setContentsMargins(0, 0, 0, 0);
    center->setSpacing(0);
    m_list->setObjectName(QStringLiteral("decalList"));
    m_list->setSelectionMode(QAbstractItemView::SingleSelection);
    m_list->setMinimumSize(kListWidth, kListHeight);
    for (const std::shared_ptr<DecalImage>& decal : m_decals)
    {
        m_list->addItem(fileNameOf(*decal));
        QListWidgetItem* const item = m_list->item(m_list->count() - 1);
        item->setFlags(Qt::ItemIsSelectable | Qt::ItemIsUserCheckable | Qt::ItemIsEnabled);
        item->setCheckState(Qt::Checked);
    }
    center->addWidget(m_list, 1);
    center->addSpacing(kGap);
    // createPreviewPanel(): the titled panel with the 200 x 200 label in its centre.
    m_previewPanel->setObjectName(QStringLiteral("previewPanel"));
    auto* previewLayout = makeChild<QVBoxLayout>(m_previewPanel);
    m_preview->setObjectName(QStringLiteral("previewLabel"));
    m_preview->setFixedSize(kPreviewSize, kPreviewSize);
    m_preview->setAlignment(Qt::AlignCenter);
    previewLayout->addWidget(m_preview, 0, Qt::AlignCenter);
    center->addWidget(m_previewPanel);
    content->addWidget(centerPanel);

    // Select all and Select none on the left, OK and Cancel on the right, each pair 5 apart.
    auto* bottomPanel = makeChild<QWidget>(this);
    bottomPanel->setObjectName(QStringLiteral("bottomPanel"));
    auto* bottom = makeChild<QHBoxLayout>(bottomPanel);
    bottom->setContentsMargins(0, 0, 0, 0);
    bottom->setSpacing(0);
    m_selectAll->setObjectName(QStringLiteral("selectAll"));
    m_selectNone->setObjectName(QStringLiteral("selectNone"));
    m_ok->setObjectName(QStringLiteral("okButton"));
    m_cancel->setObjectName(QStringLiteral("cancelButton"));
    for (QPushButton* const button : {m_selectAll, m_selectNone, m_ok, m_cancel})
    {
        makePlain(*button);
    }
    bottom->addWidget(m_selectAll);
    bottom->addSpacing(kButtonGap);
    bottom->addWidget(m_selectNone);
    bottom->addStretch(1);
    bottom->addWidget(m_ok);
    bottom->addSpacing(kButtonGap);
    bottom->addWidget(m_cancel);
    content->addWidget(bottomPanel);

    // The first row selected (Java: setSelectedIndex(0), before its listeners), then the
    // listeners and the preview of that row.
    if (!m_decals.empty())
    {
        m_list->setCurrentRow(0);
    }
    connect(m_list, &QListWidget::itemChanged, this, [this](const QListWidgetItem* item) {
        if (item != nullptr)
        {
            itemChanged(*item);
        }
    });
    connect(m_list, &QListWidget::itemSelectionChanged, this,
            guarded([this] { updatePreview(); }, QStringLiteral("Decal preview")));
    connect(m_selectAll, &QPushButton::clicked, this, [this] { selectAll(); });
    connect(m_selectNone, &QPushButton::clicked, this, [this] { selectNone(); });
    connect(m_ok, &QPushButton::clicked, this, [this] { approve(); });
    connect(m_cancel, &QPushButton::clicked, this, &QDialog::reject);
    m_list->viewport()->installEventFilter(this);
    updatePreview();
}

ExportDecalSelectionDialog::~ExportDecalSelectionDialog() = default;

bool ExportDecalSelectionDialog::eventFilter(QObject* watched, QEvent* event)
{
    // Java: every left press on a row selects it (the JList's BasicListUI handler), also the press
    // within 24 pixels of the row's left edge that the dialog's MouseAdapter takes as a toggle.
    // Qt's delegate takes a press on the check box before the list could select its row, so the row
    // is selected here and the press goes on to the list, which ticks or unticks it. A press with a
    // modifier is left to the list (Ctrl toggles the selection, in Java too).
    if (event->type() == QEvent::MouseButtonPress && watched == m_list->viewport())
    {
        if (const auto* press = dynamic_cast<const QMouseEvent*>(event);
            press != nullptr && press->button() == Qt::LeftButton &&
            press->modifiers() == Qt::NoModifier)
        {
            if (const QModelIndex index = m_list->indexAt(press->position().toPoint());
                index.isValid())
            {
                makePressedIndexCurrent(*m_list, index);
            }
        }
    }
    return QDialog::eventFilter(watched, event);
}

std::optional<std::vector<std::shared_ptr<DecalImage>>> ExportDecalSelectionDialog::ask(
    QWidget* parent, const UserPrompts::ExportDecalsRequest& request, UserPrompts& prompts)
{
    ModalDialog<ExportDecalSelectionDialog> dialog(parent, request.decals, prompts);
    dialog.exec();
    const ExportDecalSelectionDialog* const answered = dialog.get();
    if (answered == nullptr || !answered->isApproved())
    {
        return std::nullopt;
    }
    return answered->selectedDecals();
}

QSize ExportDecalSelectionDialog::previewSize(const QSize& source)
{
    QTROCKET_ASSERT(source.width() > 0 && source.height() > 0);
    // Java: Math.min(1.0, Math.min(maxWidth / width, maxHeight / height)), then
    // Math.max(1, Math.round(side * scale)).
    const double scale  = std::min({static_cast<double>(kPreviewSize) / source.width(),
                                    static_cast<double>(kPreviewSize) / source.height(), 1.0});
    const auto   scaled = [scale](int length) {
        return std::max(1, static_cast<int>(MathUtil::javaRound(length * scale)));
    };
    return {scaled(source.width()), scaled(source.height())};
}

QString ExportDecalSelectionDialog::fileNameOf(const DecalImage& decal)
{
    // Java's File drops the separators that end its path before getName() takes the last part.
    QString name = QtStrings::fromUtf8(decal.getName());
    while (name.size() > 1 && isSeparator(name.back()))
    {
        name.chop(1);
    }
    return QtStrings::fromPath(QtStrings::toPath(name).filename());
}

UserPrompts::Message ExportDecalSelectionDialog::selectionRequiredMessage()
{
    return {.severity = UserPrompts::Severity::INFORMATION,
            //: OptionPane.messageDialogTitle (Swing's own text, not messages.properties)
            .title = tr("Message"),
            //: ExportDecalDialog.selection.required
            .lines = QStringList{tr("Select at least one decal to export.")}};
}

void ExportDecalSelectionDialog::itemChanged(const QListWidgetItem& item)
{
    const int row = m_list->row(&item);
    if (row < 0 || static_cast<std::size_t>(row) >= m_decals.size())
    {
        return;
    }
    // Java's LinkedHashSet: a decal ticked again goes last.
    const std::shared_ptr<DecalImage>& decal  = m_decals[static_cast<std::size_t>(row)];
    const auto                         found  = std::ranges::find(m_selected, decal);
    const bool                         ticked = item.checkState() == Qt::Checked;
    if (ticked && found == m_selected.end())
    {
        m_selected.push_back(decal);
    }
    else if (!ticked && found != m_selected.end())
    {
        m_selected.erase(found);
    }
}

void ExportDecalSelectionDialog::selectAll()
{
    // Java: clear(), then every decal in the list's order.
    m_selected = m_decals;
    for (int row = 0; row < m_list->count(); ++row)
    {
        m_list->item(row)->setCheckState(Qt::Checked);
    }
}

void ExportDecalSelectionDialog::selectNone()
{
    m_selected.clear();
    for (int row = 0; row < m_list->count(); ++row)
    {
        m_list->item(row)->setCheckState(Qt::Unchecked);
    }
}

void ExportDecalSelectionDialog::approve()
{
    if (m_selected.empty())
    {
        // The message's event loop may take the dialog with its parent: nothing after it.
        m_prompts->showMessage(this, selectionRequiredMessage());
        return;
    }
    m_approved = true;
    accept();
}

void ExportDecalSelectionDialog::updatePreview()
{
    // A label's text replaces its picture, and its picture its text (Java: setIcon() and
    // setText()).
    const QList<QListWidgetItem*> selected = m_list->selectedItems();
    if (selected.isEmpty())
    {
        //: ExportDecalSelectionDialog.preview.none
        m_preview->setText(tr("Select a decal to see its preview."));
        return;
    }
    const int row = m_list->row(selected.front());
    if (row < 0 || static_cast<std::size_t>(row) >= m_decals.size())
    {
        return;
    }
    const QImage image = imageOf(*m_decals[static_cast<std::size_t>(row)]);
    if (image.isNull() || image.width() <= 0 || image.height() <= 0)
    {
        //: ExportDecalSelectionDialog.preview.unavailable
        m_preview->setText(tr("Preview unavailable."));
        return;
    }
    // Java: Image.getScaledInstance(SCALE_SMOOTH).
    const QSize size = previewSize(image.size());
    m_preview->setPixmap(QPixmap::fromImage(
        size == image.size()
            ? image
            : image.scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)));
}

}  // namespace QtRocket::Gui

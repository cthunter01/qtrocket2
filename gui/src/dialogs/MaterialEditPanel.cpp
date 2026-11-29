#include "QtRocket/gui/dialogs/MaterialEditPanel.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <optional>
#include <utility>
#include <vector>

#include <QAbstractItemModel>
#include <QAbstractItemView>
#include <QColor>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QModelIndex>
#include <QObject>
#include <QPalette>
#include <QPointer>
#include <QPushButton>
#include <QString>
#include <QStyleOptionViewItem>
#include <QStyledItemDelegate>
#include <QTableView>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>
#include <QtContainerFwd>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/dialogs/MaterialTableModel.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/StyledLabel.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/material/MaterialDatabase.h"
#include "QtRocket/material/MaterialStorage.h"
#include "QtRocket/rocket/ComponentChangeEvent.h"
#include "QtRocket/rocket/MaterialUse.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

namespace
{

/// The application's databases in the order Java's Revert all empties them.
constexpr std::array<Material::Type, 3> kRevertApplicationTypes{
    Material::Type::LINE, Material::Type::SURFACE, Material::Type::BULK};

/// The design's databases in the order Java's Revert all empties them.
constexpr std::array<Material::Type, 3> kRevertDocumentTypes{
    Material::Type::BULK, Material::Type::SURFACE, Material::Type::LINE};

/// Java's Color.GRAY, the text of a dimmed row (MaterialCellRenderer).
constexpr int kGrayLevel = 128;

/// The context of the page's guarded slots.
[[nodiscard]] QString context()
{
    return QStringLiteral("Materials page");
}

/// Whether @p a and @p b are the same material, every field and flag exactly (Material's
/// equality allows a tolerance and ignores the flags).
[[nodiscard]] bool identical(const Material& a, const Material& b) noexcept
{
    return a.getType() == b.getType() && a.getName() == b.getName() &&
           a.getDensity() == b.getDensity() &&
           a.getInPlaneShearModulus() == b.getInPlaneShearModulus() &&
           a.getGroup() == b.getGroup() && a.isUserDefined() == b.isUserDefined() &&
           a.isDocumentMaterial() == b.isDocumentMaterial();
}

/// identical() of every material of @p a and @p b, in order.
[[nodiscard]] bool identical(const std::vector<Material>& a, const std::vector<Material>& b)
{
    return std::ranges::equal(
        a, b, [](const Material& left, const Material& right) { return identical(left, right); });
}

/// The user-defined materials of @p database, copied (a removal invalidates its references).
[[nodiscard]] std::vector<Material> userDefinedOf(const MaterialDatabase& database)
{
    std::vector<Material> materials;
    for (const Material& material : database)
    {
        if (material.isUserDefined())
        {
            materials.push_back(material);
        }
    }
    return materials;
}

/// Whether @p database holds a user-defined material.
[[nodiscard]] bool holdsUserDefined(const MaterialDatabase& database)
{
    return std::ranges::any_of(database,
                               [](const Material& material) { return material.isUserDefined(); });
}

/// The table's delegate (Java's MaterialCellRenderer): a dimmed row is drawn in Java's
/// Color.GRAY also while it is selected, where Qt's delegate draws a selected cell in the
/// palette's highlighted text whatever its foreground.
class MaterialCellDelegate final : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;

protected:
    void initStyleOption(QStyleOptionViewItem* option, const QModelIndex& index) const override
    {
        QStyledItemDelegate::initStyleOption(option, index);
        if (index.data(MaterialTableModel::kDimmedRole).toBool())
        {
            const QColor gray(kGrayLevel, kGrayLevel, kGrayLevel);
            option->palette.setColor(QPalette::Text, gray);
            option->palette.setColor(QPalette::HighlightedText, gray);
        }
    }
};

}  // namespace

MaterialEditPanel::MaterialEditPanel(OpenRocketDocument& document, MaterialStorage& application,
                                     UserPrompts& prompts, OpenDocuments openDocuments,
                                     QWidget* parent)
  : QWidget(parent),
    m_document(&document),
    m_application(&application),
    m_prompts(&prompts),
    m_openDocuments(std::move(openDocuments)),
    m_model(makeChild<MaterialTableModel>(this, application, document.getDocumentMaterials()))
{
    setObjectName(QStringLiteral("materialEditPanel"));
    buildLayout();

    connect(m_addButton, &QPushButton::clicked, this,
            guarded([this] { newMaterial(); }, context()));
    connect(m_editButton, &QPushButton::clicked, this,
            guarded([this] { editMaterial(); }, context()));
    connect(m_deleteButton, &QPushButton::clicked, this,
            guarded([this] { deleteMaterial(); }, context()));
    connect(m_revertButton, &QPushButton::clicked, this,
            guarded([this] { revertAll(); }, context()));
    // Java's ListSelectionListener; a new order may make another row the lowest selected one.
    connect(m_table->selectionModel(), &QItemSelectionModel::selectionChanged, this,
            guarded([this] { updateButtons(); }, context()));
    connect(m_model, &QAbstractItemModel::layoutChanged, this,
            guarded([this] { updateButtons(); }, context()));
    // Java: a double click clicks Edit (editButton.doClick()); here in the next turn of the event
    // loop, outside the table's mouse handler (see the class comment).
    const auto clickEdit = guarded([this] { m_editButton->click(); }, context());
    connect(m_table, &QAbstractItemView::doubleClicked, this,
            [this, clickEdit] { QTimer::singleShot(0, this, clickEdit); });
    updateButtons();
}

MaterialEditPanel::~MaterialEditPanel() = default;

void MaterialEditPanel::buildLayout()
{
    // MigLayout("fill"): the table "spanx, grow 100, wrap"; New, Edit and Delete "gap rel rel
    // para para, split 3, growx 1" (Delete "wrap unrel"); Revert all "gap rel rel para para, w
    // 80lp, right, wrap unrel"; the note "span".
    auto* layout = makeChild<QVBoxLayout>(this);

    m_table = makeChild<QTableView>(this);
    m_table->setObjectName(QStringLiteral("table"));
    m_table->setModel(m_model);
    m_table->setItemDelegate(makeChild<MaterialCellDelegate>(m_table));
    // JTable: whole rows, several of them (MULTIPLE_INTERVAL_SELECTION), no row header, no
    // editing.
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSortingEnabled(false);
    m_table->verticalHeader()->hide();
    QHeaderView& header = *m_table->horizontalHeader();
    header.setSectionResizeMode(QHeaderView::ResizeToContents);
    header.setSectionResizeMode(MaterialTableModel::kMaterialColumn, QHeaderView::Stretch);
    m_model->connectHeader(header);
    layout->addWidget(m_table, 1);
    layout->addSpacing(kParagraphGap);

    auto* buttonPanel = makeChild<QWidget>(this);
    buttonPanel->setObjectName(QStringLiteral("buttonPanel"));
    auto* buttons = makeChild<QHBoxLayout>(buttonPanel);
    buttons->setContentsMargins(kRelatedGap, 0, kRelatedGap, 0);
    buttons->setSpacing(kRelatedGap);
    //: matedtpan.but.new
    m_addButton = makeChild<QPushButton>(buttonPanel, tr("New"));
    m_addButton->setObjectName(QStringLiteral("addButton"));
    //: matedtpan.col.but.ttip.New
    m_addButton->setToolTip(tr("Add a new material"));
    //: matedtpan.but.edit
    m_editButton = makeChild<QPushButton>(buttonPanel, tr("Edit"));
    m_editButton->setObjectName(QStringLiteral("editButton"));
    //: matedtpan.but.ttip.edit
    m_editButton->setToolTip(tr("Edit an existing material"));
    //: matedtpan.but.delete
    m_deleteButton = makeChild<QPushButton>(buttonPanel, tr("Delete"));
    m_deleteButton->setObjectName(QStringLiteral("deleteButton"));
    //: matedtpan.but.ttip.delete
    m_deleteButton->setToolTip(tr("Delete a user-defined material"));
    for (QPushButton* const button : {m_addButton, m_editButton, m_deleteButton})
    {
        // "growx 1": the three share the row.
        buttons->addWidget(button, 1);
    }
    layout->addWidget(buttonPanel);
    layout->addSpacing(kUnrelatedGap);

    auto* revertPanel = makeChild<QWidget>(this);
    revertPanel->setObjectName(QStringLiteral("revertPanel"));
    auto* revert = makeChild<QHBoxLayout>(revertPanel);
    revert->setContentsMargins(kRelatedGap, 0, kRelatedGap, 0);
    revert->addStretch(1);
    //: matedtpan.but.revertall
    m_revertButton = makeChild<QPushButton>(revertPanel, tr("Revert all"));
    m_revertButton->setObjectName(QStringLiteral("revertButton"));
    //: matedtpan.but.ttip.revertall
    m_revertButton->setToolTip(tr("Delete all user-defined materials"));
    m_revertButton->setMinimumWidth(kRevertAllWidth);
    revert->addWidget(m_revertButton);
    layout->addWidget(revertPanel);
    layout->addSpacing(kUnrelatedGap);

    m_note = makeChild<StyledLabel>(
        this,
        //: matedtpan.lbl.edtmaterials
        tr("<html>Editing application materials will not affect existing rocket designs. "
           "<br>Editing document materials <b>does</b> affect the rocket design using the "
           "material.</html>"),
        kNoteSize, StyledLabel::Style::ITALIC);
    m_note->setObjectName(QStringLiteral("editMaterialsNote"));
    layout->addWidget(m_note);
}

// ------------------------------------------------------------------------------ the selection

int MaterialEditPanel::selectedRow() const
{
    int lowest = -1;
    for (const QModelIndex& index : m_table->selectionModel()->selectedIndexes())
    {
        if (index.isValid() && (lowest < 0 || index.row() < lowest))
        {
            lowest = index.row();
        }
    }
    return lowest;
}

std::optional<Material> MaterialEditPanel::selectedMaterial() const
{
    const int row = selectedRow();
    if (row < 0)
    {
        return std::nullopt;
    }
    return m_model->material(row);
}

void MaterialEditPanel::updateButtons()
{
    // Java: setButtonStates(), MaterialEditPanel.java:489-541.
    const std::optional<Material> selected = selectedMaterial();
    m_addButton->setEnabled(true);
    m_editButton->setEnabled(selected.has_value());
    m_deleteButton->setEnabled(selected.has_value() && selected->isUserDefined());
    const bool userDefined = holdsUserDefined(m_application->bulkMaterials()) ||
                             holdsUserDefined(m_application->surfaceMaterials()) ||
                             holdsUserDefined(m_application->lineMaterials()) ||
                             holdsUserDefined(m_document->getDocumentMaterials().allMaterials());
    m_revertButton->setEnabled(userDefined);
}

// ------------------------------------------------------------------------------ the actions

void MaterialEditPanel::newMaterial()
{
    // Java: MaterialEditPanel.java:184-205.
    const QPointer<MaterialEditPanel>                      alive(this);
    const std::optional<UserPrompts::CustomMaterialAnswer> answer =
        m_prompts->askCustomMaterial(window(), {
                                                   //: matedtpan.title.Addcustmaterial
                                                   .title         = tr("Add a custom material"),
                                                   .note          = QString(),
                                                   .material      = std::nullopt,
                                                   .copyTypeOnly  = false,
                                                   .addToDatabase = true,
                                               });
    // The dialog's event loop may have closed the window and the page with it.
    if (!answer.has_value() || alive.isNull())
    {
        return;
    }
    const std::vector<Material> before = documentMaterials();
    addToDatabase(materialOf(*answer));
    fireChange(before, false);
}

void MaterialEditPanel::editMaterial()
{
    // Java: MaterialEditPanel.java:208-276, on the lowest selected row.
    const std::optional<Material> selected = selectedMaterial();
    if (!selected.has_value())
    {
        return;
    }
    // The selection's copy: the removal below invalidates what the storages hand out.
    const Material& old = *selected;
    // Java chooses the dialog by isUserDefined() and what to do after OK by isDocumentMaterial():
    // a document material that is not user-defined (the copy of a built-in that New or the combo
    // box's "Add custom material" gives a design, or an Edit of a built-in with Add unticked) is
    // edited as a document material, and only an application built-in takes OpenRocket bug 74's
    // path below.
    const bool builtin = !old.isUserDefined() && !old.isDocumentMaterial();
    //: matedtpan.title.Editmaterial
    QString title = tr("Edit material");
    QString note;
    if (!old.isUserDefined())
    {
        //: matedtpan.title.Addcustmaterial
        title = tr("Add a custom material");
        //: matedtpan.title2.Editmaterial
        note = tr("The built-in materials cannot be modified.");
    }
    const UserPrompts::CustomMaterialRequest request{
        .title         = title,
        .note          = note,
        .material      = old,
        .copyTypeOnly  = false,
        .addToDatabase = !old.isDocumentMaterial(),
    };
    const QPointer<MaterialEditPanel>                      alive(this);
    const std::optional<UserPrompts::CustomMaterialAnswer> answer =
        m_prompts->askCustomMaterial(window(), request);
    if (!answer.has_value() || alive.isNull())
    {
        return;
    }
    if (answer->type != old.getType())
    {
        bug("The custom material dialog answered another type than the edited material's");
    }
    const std::vector<Material> before = documentMaterials();
    if (builtin)
    {
        // OpenRocket bug 74: Java removes the built-in material from the application for the
        // session (removeMaterial(m, false) of every material) and gives it to every design that
        // uses it as a document material, although the dialog says that it cannot be modified.
        // Here it stays as it is, and only the dialog's material is added. findMaterial() runs
        // before any removal, so an unchanged material is a copy of the built-in itself: with Add
        // ticked the application's database does not take it twice (nothing changes); with Add
        // unticked the page's design gets it as a document material that is not user-defined
        // (Delete and Revert all leave it, as Java's do every such row; Edit changes or removes
        // it), where Java, having removed the built-in, gives the design a user-defined copy.
        addToDatabase(materialOf(*answer));
        fireChange(before, false);
        return;
    }
    // Remove the original material first (Java's removeMaterial(m, false): no check, no message),
    // so that findMaterial() below no longer finds it.
    if (old.isDocumentMaterial())
    {
        m_document->getDocumentMaterials().removeMaterial(old);
    }
    else
    {
        m_application->removeMaterial(old);
    }
    const Material edited        = materialOf(*answer);
    bool           rocketChanged = false;
    if (old.isDocumentMaterial())
    {
        // Java loads the new values into the material itself (m.loadFrom(mat)), which every
        // component holding that instance and the undo history's copies of them share. OpenRocket
        // bug 73: a design opened from a file holds an instance per component, of which the edit
        // changes one; here every component equal to it is reached (OpenRocketDocument::
        // replaceMaterial(), which fires the design's MASS_CHANGE when its rocket held it). An
        // unchanged material changes nothing (OpenRocket bug 85).
        if (!identical(old, edited))
        {
            rocketChanged = m_document->replaceMaterial(old, edited);
        }
        addToDatabase(edited);
    }
    else
    {
        // Editing an application material does not affect the designs: those that use it keep it
        // as a document material, also after an unchanged Edit (as Java's), which so marks the
        // page's design modified when it uses the material.
        convertToDocumentMaterial(old);
        addToDatabase(edited);
    }
    fireChange(before, rocketChanged);
}

void MaterialEditPanel::deleteMaterial()
{
    // Java: MaterialEditPanel.java:279-297, on the lowest selected row: user-defined materials
    // only.
    const std::optional<Material> selected = selectedMaterial();
    if (!selected.has_value() || !selected->isUserDefined())
    {
        return;
    }
    const std::vector<Material> before = documentMaterials();
    if (!removeCheckingUse(*selected))
    {
        return;
    }
    fireChange(before, false);
}

void MaterialEditPanel::revertAll()
{
    // Java: MaterialEditPanel.java:300-356.
    const QPointer<MaterialEditPanel> alive(this);
    const bool yes = m_prompts->askYesNo(this, {
                                                   .severity = UserPrompts::Severity::WARNING,
                                                   //: matedtpan.title.Revertall
                                                   .title = tr("Revert all?"),
                                                   //: matedtpan.title.Deletealluser-defined
                                                   .text = tr("Delete all user-defined materials?"),
                                               });
    if (!yes || alive.isNull())
    {
        return;
    }
    const std::vector<Material> before = documentMaterials();
    // OpenRocket bug 81: Java removes every user-defined material, also those components use: an
    // application one is then not kept for the designs, a document one goes from the design's
    // list. Here Delete's rules apply without their messages: an application material in use
    // becomes a document material of every design that uses it, a document material in use stays.
    for (const Material::Type type : kRevertApplicationTypes)
    {
        for (const Material& material : userDefinedOf(m_application->database(type)))
        {
            convertToDocumentMaterial(material);
            m_application->removeMaterial(material);
        }
    }
    MaterialStorage& designMaterials = m_document->getDocumentMaterials();
    for (const Material::Type type : kRevertDocumentTypes)
    {
        for (const Material& material : userDefinedOf(designMaterials.database(type)))
        {
            if (!isInUse(material))
            {
                designMaterials.removeMaterial(material);
            }
        }
    }
    fireChange(before, false);
}

// ------------------------------------------------------------------------------ the helpers

std::vector<OpenRocketDocument*> MaterialEditPanel::designs() const
{
    std::vector<OpenRocketDocument*> open;
    if (m_openDocuments)
    {
        open = m_openDocuments();
    }
    std::erase(open, nullptr);
    if (std::ranges::find(open, m_document) == open.end())
    {
        open.insert(open.begin(), m_document);
    }
    return open;
}

std::vector<MaterialEditPanel::DesignUse> MaterialEditPanel::componentsUsingMaterial(
    const Material& material) const
{
    // Java: getComponentsThatUseMaterial(), MaterialEditPanel.java:462-486 (OpenRocket bug 80,
    // the fillets: MaterialUse).
    std::vector<DesignUse> uses;
    for (const OpenRocketDocument* const design : designs())
    {
        std::vector<const RocketComponent*> components =
            MaterialUse::componentsUsingMaterial(design->getRocket(), material);
        if (!components.empty())
        {
            uses.push_back({.document = design, .components = std::move(components)});
        }
    }
    return uses;
}

bool MaterialEditPanel::isInUse(const Material& material) const
{
    return std::ranges::any_of(designs(), [&material](const OpenRocketDocument* design) {
        return !MaterialUse::componentsUsingMaterial(design->getRocket(), material).empty();
    });
}

void MaterialEditPanel::convertToDocumentMaterial(const Material& material) const
{
    Material documentMaterial = material;
    documentMaterial.setDocumentMaterial(true);
    for (OpenRocketDocument* const design : designs())
    {
        if (!MaterialUse::componentsUsingMaterial(design->getRocket(), material).empty())
        {
            design->getDocumentMaterials().addMaterial(documentMaterial);
        }
    }
}

void MaterialEditPanel::addToDatabase(const Material& material)
{
    // Java: addMaterial(), MaterialEditPanel.java:403-409.
    if (material.isDocumentMaterial())
    {
        m_document->getDocumentMaterials().addMaterial(material);
    }
    else
    {
        m_application->addMaterial(material);
    }
}

bool MaterialEditPanel::removeCheckingUse(const Material& material)
{
    // Java: removeMaterial(m, true), MaterialEditPanel.java:411-436.
    const std::vector<DesignUse> uses = componentsUsingMaterial(material);
    if (uses.empty())
    {
        if (material.isDocumentMaterial())
        {
            m_document->getDocumentMaterials().removeMaterial(material);
        }
        else
        {
            m_application->removeMaterial(material);
        }
        return true;
    }
    const QPointer<MaterialEditPanel> alive(this);
    const QString                     list = designComponentsText(uses);
    if (material.isDocumentMaterial())
    {
        // In use: it stays.
        m_prompts->showMessage(
            this, {
                      .severity = UserPrompts::Severity::WARNING,
                      //: matedtpan.dlg.RemoveUsedMaterial.Document.title
                      .title = tr("Cannot remove material"),
                      //: matedtpan.dlg.RemoveUsedMaterial.Document.msg (%s: the designs and their
                      //: components)
                      .lines = {tr("<html>The material cannot be removed because it is used in the "
                                   "following designs and components: <br>%1</html>")
                                    .arg(list)},
                  });
        return !alive.isNull();
    }
    m_prompts->showMessage(
        this, {
                  .severity = UserPrompts::Severity::WARNING,
                  //: matedtpan.dlg.RemoveUsedMaterial.Application.title
                  .title = tr("Material used by component(s)"),
                  //: matedtpan.dlg.RemoveUsedMaterial.Application.msg (%s: the designs and their
                  //: components)
                  .lines = {tr("<html>The material is currently used in the following designs and "
                               "components: <br>%1 <br>The material will be converted from an "
                               "Application material to a Document material.</html>")
                                .arg(list)},
              });
    // The message's event loop may have closed the page, or other designs: they are asked for
    // again.
    if (alive.isNull())
    {
        return false;
    }
    m_application->removeMaterial(material);
    // OpenRocket bug 76: Java gives it to the page's design only, whether it uses it or not; here
    // every design that uses it gets it, as Edit does.
    convertToDocumentMaterial(material);
    return true;
}

QString MaterialEditPanel::designComponentsText(const std::vector<DesignUse>& uses)
{
    // Java: formatDocumentComponentsMap(), MaterialEditPanel.java:438-455. OpenRocket bug 84: the
    // names go into the HTML escaped.
    QString text;
    for (const DesignUse& use : uses)
    {
        const std::optional<std::filesystem::path>& file = use.document->getFile();
        // Java's literal "Unsaved", no text of messages.properties.
        text += file.has_value() ? QtStrings::fromPath(file->filename()).toHtmlEscaped()
                                 : QStringLiteral("&lt;Unsaved&gt;");
        text += QStringLiteral(": ");
        QStringList names;
        for (const RocketComponent* const component : use.components)
        {
            names.append(QtStrings::fromUtf8(component->getName()).toHtmlEscaped());
        }
        text += names.join(QStringLiteral(", "));
        text += QStringLiteral("<br>");
    }
    return text;
}

Material MaterialEditPanel::materialOf(const UserPrompts::CustomMaterialAnswer& answer) const
{
    // CustomMaterialDialog.getMaterial(): the application's material of these fields, or a new
    // user-defined one (a copy either way: OpenRocket bug 75), then setDocumentMaterial(!add).
    Material material =
        m_application->findMaterial(answer.type, QtStrings::toUtf8(answer.name), answer.density,
                                    answer.inPlaneShearModulus, answer.group);
    material.setDocumentMaterial(!answer.addToDatabase);
    return material;
}

std::vector<Material> MaterialEditPanel::documentMaterials() const
{
    const MaterialDatabase all = m_document->getDocumentMaterials().allMaterials();
    std::vector<Material>  materials(all.begin(), all.end());
    return materials;
}

void MaterialEditPanel::fireChange(const std::vector<Material>& before, bool rocketChanged)
{
    // Java: fireChange(), MaterialEditPanel.java:381-385, then setButtonStates().
    m_model->refresh();
    // OpenRocket bug 85: Java fires the MASS_CHANGE after every action, so that a change of the
    // application's materials alone marks the design modified; here only a change of the
    // design's components (replaceMaterial() fired it) or of its document materials does.
    if (!rocketChanged && !identical(documentMaterials(), before))
    {
        m_document->getRocket().fireComponentChangeEvent(ComponentChangeEvent::kMassChange);
    }
    updateButtons();
}

}  // namespace QtRocket::Gui

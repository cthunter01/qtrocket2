#pragma once

#include <functional>
#include <optional>
#include <vector>

#include <QObject>
#include <QString>
#include <QWidget>

#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/material/Material.h"

class QPushButton;
class QTableView;

namespace QtRocket
{
class MaterialStorage;
class OpenRocketDocument;
class RocketComponent;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class MaterialTableModel;
class StyledLabel;

/// The Materials page of the preferences dialog (OpenRocket's MaterialEditPanel, swing
/// gui/dialogs/preferences/MaterialEditPanel.java), over the design of the window the dialog
/// belongs to: the table of the application's and the design's materials (MaterialTableModel, in
/// a QTableView: several rows can be selected, every action acts on the lowest selected row, as
/// JTable.getSelectedRow(); a header click sorts; a double click on a row is Edit), below it New,
/// Edit and Delete side by side, Revert all at the right, and the italic note
/// matedtpan.lbl.edtmaterials ("Editing application materials will not affect existing rocket
/// designs. Editing document materials does affect the rocket design using the material.", two
/// points smaller). It writes at once: the dialog's OK, Apply and Cancel do nothing for materials
/// (the preferences store follows the application's materials through
/// storeUserMaterialChanges(), and the dialog's Cancel keeps the user materials as they are:
/// OpenRocket bug 82, PreferencesDialog). The preferences dialog shows the page as its tab
/// "Materials" (util/PreferencesTab::MATERIALS, PreferencesDialog::materialsPage()).
///
/// The buttons (setButtonStates(), after every action and selection change): New (matedtpan.but.
/// new, tooltip matedtpan.col.but.ttip.New "Add a new material") always enabled; Edit
/// (matedtpan.but.edit, "Edit an existing material") while a row is selected; Delete
/// (matedtpan.but.delete, "Delete a user-defined material") while the lowest selected row's
/// material is user-defined; Revert all (matedtpan.but.revertall, "Delete all user-defined
/// materials") while the application's or the design's materials hold a user-defined one.
///
/// The actions, as Java's (each through UserPrompts, and each ending with the table's refresh,
/// which clears the selection and keeps the sort keys):
/// - New: askCustomMaterial() with the title matedtpan.title.Addcustmaterial "Add a custom
///   material", no material and "Add material to application database" ticked; the answer's
///   material (MaterialStorage::findMaterial() of the application's materials:
///   CustomMaterialDialog.getMaterial()), a document material unless Add was ticked, is added to
///   the design's materials or the application's.
/// - Edit of the lowest selected row's material m: askCustomMaterial() with m, titled "Edit
///   material" (matedtpan.title.Editmaterial) for a user-defined m and "Add a custom material"
///   with the note matedtpan.title2.Editmaterial "The built-in materials cannot be modified." for
///   one that is not (a built-in, or a design's copy of one), Add ticked unless m is a document
///   material. On OK an m other than an application built-in is removed (from the design's
///   materials or the application's) and only then the answer's material made (findMaterial(),
///   which so no longer finds m), a document material unless Add was ticked. A document m
///   (user-defined or not, as Java decides by isDocumentMaterial()) is replaced by it in the
///   design (OpenRocketDocument::replaceMaterial(): every component holding m, in the rocket and in
///   every state of the undo history, not undoable, as Java's m.loadFrom()), which is added to the
///   design's or the application's materials. An application m used by a component of an open
///   design (MaterialUse::componentsUsingMaterial()) becomes a document material of every design
///   that uses it (their components keep it), also when the Edit changed nothing, and the new
///   material is added to the design's or the application's materials.
/// - Delete of the lowest selected row's material, only a user-defined one: a document material
///   that a component of an open design uses stays, with the warning "Cannot remove material"
///   (matedtpan.dlg.RemoveUsedMaterial.Document.title and .msg) that lists the designs and the
///   components; an application material in use is removed after the warning "Material used by
///   component(s)" (.Application.title, .msg) and becomes a document material of every design that
///   uses it; a material no component uses is removed. The lists say per design "<the file's name,
///   or &lt;Unsaved&gt;>: <component>, <component><br>" (Java's literal "Unsaved"), the designs
///   in the order of the open documents (Java: of a HashMap, any order).
/// - Revert all: askYesNo() (WARNING, matedtpan.title.Revertall "Revert all?",
///   matedtpan.title.Deletealluser-defined "Delete all user-defined materials?"); on Yes every
///   user-defined material goes from the application's materials and from the design's, by
///   Delete's rules without their messages (OpenRocket bug 81, below).
/// The open designs are those of the environment (the WindowManager's, as for the General page),
/// and the page's own design when they leave it out; they are asked for again after each question
/// (a design may have closed meanwhile), and no component pointer outlives a question.
///
/// Deviations from OpenRocket (each documented where it is made):
/// - OpenRocket bug 73: an edit of a document material reaches every component of the design that
///   holds an equal material (Material::operator==), also in a design opened from a file, whose
///   components hold an instance each in Java, of which the edit changes one.
/// - OpenRocket bug 74: Edit of an application built-in material removes nothing and converts
///   nothing: the built-in stays in the application, no design that uses it gets it as a document
///   material, and only the dialog's material is added, made by findMaterial() before any
///   removal. A changed material is a new user-defined one. An unchanged one is a copy of the
///   built-in: with Add ticked the application's database does not take it twice, so nothing
///   changes; with Add unticked the page's design gets it as a document material that is not
///   user-defined (marked modified; Delete and Revert all leave such a row, as Java's do, and
///   Edit changes it or, with Add ticked, removes it). Java removes the built-in for the session,
///   stores a user-defined copy of it (in the application, or with Add unticked in the design)
///   and converts the built-in in every design that uses it.
/// - OpenRocket bug 75, by construction: findMaterial() gives a copy, so a new material equal to
///   an application material does not turn the application's into a document material.
/// - OpenRocket bug 76: Delete of an application material in use makes it a document material of
///   every open design that uses it, as Edit does; Java gives it to the design of the preferences
///   dialog only, whether it uses it or not.
/// - OpenRocket bug 77: a built-in row is dimmed by its own material (MaterialTableModel).
/// - OpenRocket bug 80 (MaterialUse): a fin set's fillet material counts as in use.
/// - OpenRocket bug 81: Revert all keeps the user materials designs still use: an application
///   material in use becomes a document material of every design that uses it, a document material
///   in use stays, the others go. Java removes them all, leaving components with materials no list
///   shows.
/// - OpenRocket bug 84: the names of the components and files in the in-use messages are escaped
///   for their HTML (QString::toHtmlEscaped()); Java's a name with '<' or '&' garbles the message.
/// - OpenRocket bug 85: the page tells the design of a change (the rocket's MASS_CHANGE, which
///   makes it unsaved) only when its components or its document materials changed; Java fires it
///   after every action, so that a change of the application's materials alone marks the design
///   modified. So an action that changes only the application's materials, an unchanged Edit of
///   a document material or of an application material the design does not use, and a refused
///   Delete leave a saved design saved; an Edit of an application material the design uses,
///   changed or not, gives the design a document copy of it and marks it modified, as Java's.
/// - A double click on a row clicks Edit in the next turn of the event loop (Java: at once, in the
///   mouse event), so that the custom material dialog does not run inside the table's mouse
///   handler.
/// - The design's MASS_CHANGE goes to the page's design only, as Java's: an open design that a
///   conversion gives a document material is not marked modified (a save of it writes the
///   material, which a reload would make a document material anyway).
/// - Layout: a QVBoxLayout with MigLayout's gaps approximated (paragraph 12 px, related 6 px,
///   unrelated 12 px); the Material column takes the width the other columns leave, which fit
///   their contents (Java's columns share the width in the ratio of their preferred widths,
///   100:15:15:15:20:15, and can be resized).
class MaterialEditPanel final : public QWidget
{
    Q_OBJECT

public:
    /// The open designs (an empty function: none but the page's own).
    using OpenDocuments = std::function<std::vector<OpenRocketDocument*>()>;

    /// MigLayout's gaps, approximated in pixels: paragraph, related and unrelated.
    static constexpr int kParagraphGap = 12;
    static constexpr int kRelatedGap   = 6;
    static constexpr int kUnrelatedGap = 12;
    /// Revert all's least width ("w 80lp").
    static constexpr int kRevertAllWidth = 80;
    /// The note's size, two points smaller (StyledLabel(text, -2, ITALIC)).
    static constexpr double kNoteSize = -2.0;

    /// The page over @p document (the design of the preferences dialog's window), the
    /// application's materials @p application and the open designs @p openDocuments, asking
    /// through @p prompts; the document, the materials and the prompts must outlive the page.
    MaterialEditPanel(OpenRocketDocument& document, MaterialStorage& application,
                      UserPrompts& prompts, OpenDocuments openDocuments, QWidget* parent);
    ~MaterialEditPanel() override;
    MaterialEditPanel(const MaterialEditPanel&)            = delete;
    MaterialEditPanel& operator=(const MaterialEditPanel&) = delete;
    MaterialEditPanel(MaterialEditPanel&&)                 = delete;
    MaterialEditPanel& operator=(MaterialEditPanel&&)      = delete;

    // ---- the widgets (named after Java's fields)

    /// The table ("table").
    [[nodiscard]] QTableView& table() const noexcept { return *m_table; }
    /// Its model.
    [[nodiscard]] MaterialTableModel& model() const noexcept { return *m_model; }
    /// New ("addButton"), Edit ("editButton"), Delete ("deleteButton"), Revert all
    /// ("revertButton").
    [[nodiscard]] QPushButton& addButton() const noexcept { return *m_addButton; }
    [[nodiscard]] QPushButton& editButton() const noexcept { return *m_editButton; }
    [[nodiscard]] QPushButton& deleteButton() const noexcept { return *m_deleteButton; }
    [[nodiscard]] QPushButton& revertButton() const noexcept { return *m_revertButton; }
    /// The note below the buttons.
    [[nodiscard]] StyledLabel& noteLabel() const noexcept { return *m_note; }

    // ---- the selection

    /// The lowest selected row of the table (JTable.getSelectedRow()), -1 for none.
    [[nodiscard]] int selectedRow() const;
    /// The material of selectedRow(), nullopt for none.
    [[nodiscard]] std::optional<Material> selectedMaterial() const;

    // ---- the texts of the messages

    /// A design that uses a material and its components that do, for an in-use message.
    struct DesignUse
    {
        const OpenRocketDocument*           document{nullptr};
        std::vector<const RocketComponent*> components;
    };

    /// Java's formatDocumentComponentsMap(): for each of @p uses "<the design's file's name, or
    /// &lt;Unsaved&gt;>: <component>, <component><br>", the names escaped for HTML (OpenRocket bug
    /// 84).
    [[nodiscard]] static QString designComponentsText(const std::vector<DesignUse>& uses);

private:
    /// The table, the buttons and the note in their layout.
    void buildLayout();
    /// Java's setButtonStates().
    void updateButtons();

    /// The actions of New, Edit, Delete and Revert all (see the class comment).
    void newMaterial();
    void editMaterial();
    void deleteMaterial();
    void revertAll();

    /// The open designs, the page's own among them.
    [[nodiscard]] std::vector<OpenRocketDocument*> designs() const;
    /// Java's getComponentsThatUseMaterial(): each open design with a component that uses
    /// @p material (MaterialUse), in the order of designs(). The pointers are valid until the
    /// next question or change of a design.
    [[nodiscard]] std::vector<DesignUse> componentsUsingMaterial(const Material& material) const;
    /// Whether a component of an open design uses @p material.
    [[nodiscard]] bool isInUse(const Material& material) const;
    /// Gives every open design that uses @p material a copy of it as a document material (Java's
    /// conversion of an application material; OpenRocket bug 76: every design).
    void convertToDocumentMaterial(const Material& material) const;
    /// Java's addMaterial(): @p material to the design's materials when it is a document
    /// material, else to the application's.
    void addToDatabase(const Material& material);
    /// Java's removeMaterial() with checkForComponentsInUse (Delete): see the class comment.
    /// False when the page went while its message was shown: nothing more may be done.
    [[nodiscard]] bool removeCheckingUse(const Material& material);
    /// The material of the custom material dialog's @p answer (CustomMaterialDialog.getMaterial()
    /// and setDocumentMaterial(!add)).
    [[nodiscard]] Material materialOf(const UserPrompts::CustomMaterialAnswer& answer) const;
    /// The design's materials with their flags, to see whether an action changed them.
    [[nodiscard]] std::vector<Material> documentMaterials() const;
    /// Java's fireChange(): the table refreshed; the design's MASS_CHANGE when its document
    /// materials differ from @p before and the rocket did not already fire one (OpenRocket bug
    /// 85); the buttons updated.
    void fireChange(const std::vector<Material>& before, bool rocketChanged);

    OpenRocketDocument* m_document;
    MaterialStorage*    m_application;
    UserPrompts*        m_prompts;
    OpenDocuments       m_openDocuments;
    MaterialTableModel* m_model{nullptr};
    QTableView*         m_table{nullptr};
    QPushButton*        m_addButton{nullptr};
    QPushButton*        m_editButton{nullptr};
    QPushButton*        m_deleteButton{nullptr};
    QPushButton*        m_revertButton{nullptr};
    StyledLabel*        m_note{nullptr};
};

}  // namespace QtRocket::Gui

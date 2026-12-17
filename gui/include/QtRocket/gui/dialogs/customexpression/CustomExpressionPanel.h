#pragma once

#include <cstddef>
#include <vector>

#include <QObject>
#include <QString>
#include <QWidget>

#include "QtRocket/document/events/DocumentChangeEvent.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/simulation/customexpression/CustomExpression.h"
#include "QtRocket/util/Signal.h"

class QEvent;
class QLabel;
class QPushButton;
class QScrollArea;
class QVBoxLayout;

namespace QtRocket
{
class OpenRocketDocument;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class UnitSelector;

/// The content of the custom expressions dialog (OpenRocket's CustomExpressionPanel, swing
/// gui/customexpression/; CustomExpressionDialog holds it): the custom expressions of one design,
/// a row each, in the order they are calculated, and the buttons that edit them.
///
/// Layout (MigLayout "fill"): a scroll area ("hmin 200lp, wmin 700lp, grow, pushy") over the rows
/// ("expressionSelectorPanel", MigLayout "gapy rel", from the top, with the tool tip
/// customExpressionPanel.lbl.CalcNote "Expressions will be calculated in the order shown."), then
/// "New expression" ("newExpressionButton", customExpressionPanel.but.NewExpression, tool tip
/// .but.ttip.NewExpression), "Import" ("importButton", .but.Import, tool tip .but.ttip.Import) and,
/// at the right, "Close" ("closeButton", dlg.but.close), each at least 100 and at most 200 pixels
/// wide ("width :100:200"); no button is the default one (Enter clicks none).
///
/// A row (Java's SingleExpression, MigLayout "ins 0"): "Name :" (customExpression.Name,
/// "nameLabel"), the name in a raised panel (" <name> ", "name": an opaque label with a raised
/// bevel border on the theme's background, ThemeColors' BACKGROUND, followed on every palette
/// change; "width 200:200:400, growx"), a filler, "Symbol :" ("symbolLabel"), the symbol the same
/// way ("symbol", "width :50:200"), a filler, "Units :" ("unitLabel") with a UnitSelector of the
/// expression's unit group ("unitSelector", "width :50:100"; CustomExpression::getType()'s group,
/// whose choice changes nothing, as in Java), a filler ("growx"), then the borderless icon
/// buttons Up ("upButton", Icons UP, tool tip customExpression.Units.but.ttip.MoveUp; hidden on
/// the first row), Down ("downButton", DOWN, .MoveDown; hidden on the last row), Edit
/// ("editButton", EDIT_EDIT, .Edit) and Delete ("deleteButton", EDIT_DELETE, .Delete). A hidden Up
/// or Down keeps its room (MigLayout's hidemode 0).
///
/// Every row stands at its preferred width at the left of the rows' panel (Java: each row added
/// with "wrap" alone to a MigLayout without "fill", which neither stretches a row nor grows
/// anything in it), so its name, symbol and unit selector are at Java's preferred widths whatever
/// their texts, kNameWidth, kSymbolWidth and kUnitWidth (Java's maxima, 400, 200 and 100, are for
/// a row given more room, which none is), and each filler at its kFillerWidth (an empty JPanel's
/// preferred width): the rows are alike, and their buttons line up after the units.
///
/// Every edit goes through the document's entry points, never into getCustomExpressions()
/// (decision O-M7-21): each that changes the list is one change event of the document, which marks
/// it modified and is not undoable (OpenRocket bug 151, the document's part, fixed by run 1):
/// - New expression: the Expression Builder of a new expression over the panel's window
///   (ExpressionBuilderDialog::createExpression()); its OK appends the expression
///   (OpenRocketDocument::importCustomExpressions() of the one: Java's addToDocument(), which adds
///   nothing when the list holds an equal expression).
/// - Edit: the builder of a copy of the row's expression (ExpressionBuilderDialog::
///   editExpression()); its OK puts the edited copy in the place of the row's expression
///   (setCustomExpressions() of the list with that row replaced: Java's builder edits the row's
///   own object). Nothing when the row no longer holds that expression once the builder closes.
/// - Delete, without a question: the first expression of the list equal to the row's
///   (OpenRocketDocument::removeCustomExpression(): Java's List.remove(Object)).
/// - Up and Down: the first expression of the list equal to the row's is swapped with the one
///   before or after it (setCustomExpressions(); Java's moveExpression(): indexOf(), then
///   Collections.swap()), nothing at an end of the list.
/// Delete, Up and Down thus act on the first of equal expressions, as in Java, which only a
/// design file can hold twice (the builder and Import never add an equal one): Delete of the
/// second removes the first (the same texts), and Up or Down of the second moves the first.
///
/// Import (importExpressions()): a design chosen through UserPrompts::askOpenFiles() (Java's
/// JFileChooser: one file, the filter importFilter() alone, "Openrocket file (*.ork)", without
/// "All Files"; the platform's title; starting in the design's folder when the design has a file,
/// else in the chooser's default, the user's home directory), loaded under the wait cursor with
/// GeneralRocketLoader and the services' loading context; its expressions are appended as copies,
/// each that the list does not hold yet (importCustomExpressions(): OpenRocket bug 154, its core
/// part); the folder of the chooser becomes the default directory (Java's
/// setDefaultDirectory(fc.getCurrentDirectory()), also after a load that failed). The load's
/// warnings are not shown, as in Java.
///
/// OpenRocket bug 154, its GUI part, fixed: a design that cannot be loaded is shown as File > Open
/// shows one (main/DocumentFileOperations: "Error opening file", with "File not found: <name>"
/// for a file that cannot be opened for reading, else "Unable to open file '<name>': <the load's
/// error>"); Java's import only logs it (CustomExpressionPanel.java:111-113), and the user sees
/// nothing happen.
///
/// The rows follow the document: they are made again when its list of expressions changes (a
/// change event of the document whose list differs from the one shown), whoever changed it;
/// Java's panel makes them again only after its own buttons.
///
/// The panel may go while one of its questions is open (the builder, the file chooser, the error
/// message: its window closed meanwhile); it then does nothing more.
///
/// Deviations from OpenRocket:
/// - The rows follow every change of the document's expressions (above).
/// - The rows panel's tool tip also shows over a row's labels (Qt hands a tool tip request to the
///   parent of a widget without one; Swing shows the panel's only over its empty parts).
/// - The labels of a name or a symbol wider than its room, and the unit selector's text, are cut
///   off at their end (Swing ends them with "...").
class CustomExpressionPanel final : public QWidget
{
    Q_OBJECT

public:
    /// The widgets of a row (Java's SingleExpression), owned by the panel.
    struct Row
    {
        QWidget*      panel{nullptr};
        QLabel*       nameLabel{nullptr};
        QLabel*       name{nullptr};
        QLabel*       symbolLabel{nullptr};
        QLabel*       symbol{nullptr};
        QLabel*       unitLabel{nullptr};
        UnitSelector* unitSelector{nullptr};
        QPushButton*  upButton{nullptr};
        QPushButton*  downButton{nullptr};
        QPushButton*  editButton{nullptr};
        QPushButton*  deleteButton{nullptr};
    };

    /// The scroll area's least size (Java: "hmin 200lp, wmin 700lp").
    static constexpr int kScrollMinimumWidth  = 700;
    static constexpr int kScrollMinimumHeight = 200;
    /// The buttons' widths: at least 100 pixels, at most 200 (Java: "width :100:200").
    static constexpr int kButtonWidth        = 100;
    static constexpr int kButtonMaximumWidth = 200;
    /// The name's width in a row, Java's preferred one ("width 200:200:400").
    static constexpr int kNameWidth = 200;
    /// The symbol's width in a row, Java's preferred one ("width :50:200").
    static constexpr int kSymbolWidth = 50;
    /// The unit selector's width in a row, Java's preferred one ("width :50:100").
    static constexpr int kUnitWidth = 50;
    /// The vertical gap between the rows (Java: "gapy rel").
    static constexpr int kRelatedGap = 6;
    /// The width of Java's empty JPanels in a row, between its groups and before its buttons (a
    /// FlowLayout's two gaps of 5).
    static constexpr int kFillerWidth = 10;
    /// The thickness of the raised border of a row's name and symbol (Swing's BevelBorder).
    static constexpr int kBevelWidth = 2;

    /// The panel of @p document's expressions, which must outlive it (as its window does), with
    /// @p services (the questions, the loading context and the preferences of Import).
    CustomExpressionPanel(OpenRocketDocument& document, const GuiServices& services,
                          QWidget* parent);
    ~CustomExpressionPanel() override;
    CustomExpressionPanel(const CustomExpressionPanel&)            = delete;
    CustomExpressionPanel& operator=(const CustomExpressionPanel&) = delete;
    CustomExpressionPanel(CustomExpressionPanel&&)                 = delete;
    CustomExpressionPanel& operator=(CustomExpressionPanel&&)      = delete;

    /// The design whose expressions the panel shows.
    [[nodiscard]] OpenRocketDocument& document() const noexcept { return *m_document; }

    /// The expressions the rows show, in order (the document's list when the rows were made).
    [[nodiscard]] const std::vector<CustomExpression>& shownExpressions() const noexcept
    {
        return m_shown;
    }
    /// The number of rows.
    [[nodiscard]] std::size_t rowCount() const noexcept { return m_rows.size(); }
    /// The widgets of the row @p index.
    /// @throws BugError when there is no such row
    [[nodiscard]] const Row& row(std::size_t index) const;

    /// The scroll area and the rows' panel in it.
    [[nodiscard]] QScrollArea& scrollArea() const noexcept { return *m_scroll; }
    [[nodiscard]] QWidget&     expressionSelectorPanel() const noexcept { return *m_rowsPanel; }
    [[nodiscard]] QPushButton& newExpressionButton() const noexcept { return *m_newExpression; }
    [[nodiscard]] QPushButton& importButton() const noexcept { return *m_import; }
    /// "Close": its owner (CustomExpressionDialog) closes the dialog with it.
    [[nodiscard]] QPushButton& closeButton() const noexcept { return *m_close; }

    /// What the buttons do (see the class comment): New expression, Import, and the row @p row's
    /// Edit, Delete, Up (@p move -1) and Down (@p move +1). A row that is not shown does nothing.
    void newExpression();
    void importExpressions();
    void editExpression(std::size_t row);
    void deleteExpression(std::size_t row);
    void moveExpression(std::size_t row, int move);

    /// Import's file filter: "Openrocket file (*.ork)" (Java's FileNameExtensionFilter("Openrocket
    /// file", "ork"), a literal that is not in messages.properties).
    [[nodiscard]] static QString importFilter();

protected:
    /// Gives the rows' names and symbols the theme's background again on a palette change.
    void changeEvent(QEvent* event) override;

private:
    /// A change event of the document: the rows again when its expressions differ from those
    /// shown.
    void documentChanged();
    /// Java's updateExpressions(): the rows of the document's expressions, the old ones deleted
    /// later (one of their buttons may be what is being clicked).
    void updateExpressions();
    /// Adds the row of @p expression, the row @p index of @p count.
    void addRow(const CustomExpression& expression, std::size_t index, std::size_t count);
    /// The theme's background on the rows' names and symbols.
    void updateColors();
    /// Whether the row @p row is shown and the document's list holds its expression at the same
    /// place.
    [[nodiscard]] bool isCurrentRow(std::size_t row) const;
    /// Shows the load failure @p line (its text) as File > Open shows one: "Error opening file".
    void showLoadFailure(const QString& line) const;

    OpenRocketDocument*                                  m_document;
    GuiServices                                          m_services;
    std::vector<CustomExpression>                        m_shown;
    std::vector<Row>                                     m_rows;
    QScrollArea*                                         m_scroll;
    QWidget*                                             m_rowsPanel;
    QVBoxLayout*                                         m_rowsLayout;
    QPushButton*                                         m_newExpression{nullptr};
    QPushButton*                                         m_import{nullptr};
    QPushButton*                                         m_close{nullptr};
    Signal<const DocumentChangeEvent&>::ScopedConnection m_documentChanges;
};

}  // namespace QtRocket::Gui

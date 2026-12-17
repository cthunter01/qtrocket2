#include "QtRocket/gui/dialogs/customexpression/CustomExpressionPanel.h"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <ios>
#include <iterator>
#include <optional>
#include <span>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include <QChar>
#include <QColor>
#include <QEvent>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPalette>
#include <QPointer>
#include <QPushButton>
#include <QScrollArea>
#include <QSizePolicy>
#include <QString>
#include <QStringList>
#include <QVBoxLayout>
#include <QWidget>
#include <Qt>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/GeneralRocketLoader.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/gui/dialogs/customexpression/ExpressionBuilderDialog.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/Icons.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/ThemeColors.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/util/WaitCursor.h"
#include "QtRocket/gui/widgets/UnitSelector.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/simulation/FlightDataType.h"
#include "QtRocket/simulation/customexpression/CustomExpression.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

namespace
{

/// The context of the panel's error reports (Guard).
[[nodiscard]] QString panelContext()
{
    return QStringLiteral("Custom expressions");
}

/// A button of the panel's bottom row, named @p name, never a default button, 100 to 200 pixels
/// wide (Java: "width :100:200").
[[nodiscard]] QPushButton* panelButton(QWidget* parent, const QString& text, const QString& name)
{
    auto* button = makeChild<QPushButton>(parent, text);
    button->setObjectName(name);
    button->setAutoDefault(false);
    button->setMinimumWidth(CustomExpressionPanel::kButtonWidth);
    button->setMaximumWidth(CustomExpressionPanel::kButtonMaximumWidth);
    return button;
}

/// A borderless icon button of a row (Java: new JButton(icon), setBorderPainted(false)), named
/// @p name, with the tool tip @p toolTip.
[[nodiscard]] QPushButton* rowButton(QWidget* parent, Icons::Id icon, const QString& toolTip,
                                     const QString& name)
{
    auto* button = makeChild<QPushButton>(parent, Icons::icon(icon), QString());
    button->setObjectName(name);
    button->setToolTip(toolTip);
    button->setFlat(true);
    button->setAutoDefault(false);
    return button;
}

/// A plain label of a row, named @p name.
[[nodiscard]] QLabel* rowLabel(QWidget* parent, const QString& text, const QString& name)
{
    auto* label = makeChild<QLabel>(parent, text);
    label->setObjectName(name);
    return label;
}

/// A row's name or symbol (Java's setLabelStyle()): " <text> " in an opaque label with a raised
/// bevel border, named @p name; the background is updateColors()'s.
[[nodiscard]] QLabel* styledRowLabel(QWidget* parent, const std::string& text, const QString& name)
{
    auto* label = makeChild<QLabel>(parent, QChar(u' ') + QtStrings::fromUtf8(text) + QChar(u' '));
    label->setObjectName(name);
    // A JLabel shows HTML only when its text starts with "<html>", which " <text> " never does.
    label->setTextFormat(Qt::PlainText);
    label->setFrameStyle(QFrame::Panel | QFrame::Raised);
    label->setLineWidth(CustomExpressionPanel::kBevelWidth);
    label->setAutoFillBackground(true);
    return label;
}

/// Whether @p file can be opened for reading: it exists, is no directory and opens (the rule of
/// File > Open's "File not found", main/DocumentFileOperations: Java's FileNotFoundException).
[[nodiscard]] bool canOpenForReading(const std::filesystem::path& file)
{
    std::error_code error;
    if (std::filesystem::is_directory(file, error))
    {
        return false;
    }
    const std::ifstream stream(file, std::ios::binary);
    return stream.is_open();
}

}  // namespace

CustomExpressionPanel::CustomExpressionPanel(OpenRocketDocument& document,
                                             const GuiServices& services, QWidget* parent)
  : QWidget(parent),
    m_document(&document),
    m_services(services),
    m_scroll(makeChild<QScrollArea>(this)),
    m_rowsPanel(makeChild<QWidget>(m_scroll)),
    m_rowsLayout(makeChild<QVBoxLayout>(m_rowsPanel))
{
    setObjectName(QStringLiteral("customExpressionPanel"));

    // MigLayout("fill"): the scroll area takes the room, the buttons below it.
    auto* layout = makeChild<QVBoxLayout>(this);

    // The rows' panel (MigLayout "gapy rel"), from the top, in a scroll area ("hmin 200lp, wmin
    // 700lp, grow, pushy, wrap").
    m_scroll->setObjectName(QStringLiteral("scroll"));
    m_scroll->setWidgetResizable(true);
    m_scroll->setMinimumSize(kScrollMinimumWidth, kScrollMinimumHeight);
    m_rowsPanel->setObjectName(QStringLiteral("expressionSelectorPanel"));
    //: customExpressionPanel.lbl.CalcNote
    m_rowsPanel->setToolTip(tr("Expressions will be calculated in the order shown."));
    m_rowsLayout->setSpacing(kRelatedGap);
    m_rowsLayout->addStretch(1);
    m_scroll->setWidget(m_rowsPanel);
    layout->addWidget(m_scroll, 1);

    // "New expression" ("split 4"), "Import", a filler ("growx") and "Close".
    auto* buttonRow = makeChild<QWidget>(this);
    auto* buttons   = makeChild<QHBoxLayout>(buttonRow);
    buttons->setContentsMargins(0, 0, 0, 0);
    //: customExpressionPanel.but.NewExpression
    m_newExpression =
        panelButton(buttonRow, tr("New expression"), QStringLiteral("newExpressionButton"));
    //: customExpressionPanel.but.ttip.NewExpression
    m_newExpression->setToolTip(tr("Add a new custom expression"));
    //: customExpressionPanel.but.Import
    m_import = panelButton(buttonRow, tr("Import"), QStringLiteral("importButton"));
    //: customExpressionPanel.but.ttip.Import
    m_import->setToolTip(tr("Import custom expressions from another .ork file"));
    //: dlg.but.close
    m_close = panelButton(buttonRow, tr("Close"), QStringLiteral("closeButton"));
    buttons->addWidget(m_newExpression);
    buttons->addWidget(m_import);
    buttons->addStretch(1);
    buttons->addWidget(m_close);
    layout->addWidget(buttonRow);

    connect(m_newExpression, &QPushButton::clicked, this,
            guarded([this] { newExpression(); }, panelContext()));
    connect(m_import, &QPushButton::clicked, this,
            guarded([this] { importExpressions(); }, panelContext()));

    m_documentChanges = m_document->documentChanged().connect(
        guarded([this] { documentChanged(); }, panelContext()));
    updateExpressions();
}

CustomExpressionPanel::~CustomExpressionPanel() = default;

const CustomExpressionPanel::Row& CustomExpressionPanel::row(std::size_t index) const
{
    if (index >= m_rows.size())
    {
        bug("No row " + std::to_string(index) + " of " + std::to_string(m_rows.size()) +
            " custom expressions");
    }
    return m_rows[index];
}

QString CustomExpressionPanel::importFilter()
{
    //: CustomExpressionPanel's file filter (not in messages.properties)
    return tr("Openrocket file") + QStringLiteral(" (*.ork)");
}

void CustomExpressionPanel::changeEvent(QEvent* event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::PaletteChange)
    {
        updateColors();
    }
}

void CustomExpressionPanel::documentChanged()
{
    if (m_document->getCustomExpressions() != m_shown)
    {
        updateExpressions();
    }
}

void CustomExpressionPanel::updateExpressions()
{
    // The old rows go later: a button of one of them may be what is being clicked.
    for (const Row& old : m_rows)
    {
        m_rowsLayout->removeWidget(old.panel);
        old.panel->hide();
        old.panel->deleteLater();
    }
    m_rows.clear();
    m_shown = m_document->getCustomExpressions();
    m_rows.reserve(m_shown.size());
    for (std::size_t index = 0; index < m_shown.size(); ++index)
    {
        addRow(m_shown[index], index, m_shown.size());
    }
    updateColors();
}

void CustomExpressionPanel::addRow(const CustomExpression& expression, std::size_t index,
                                   std::size_t count)
{
    // Java: SingleExpression, MigLayout("ins 0").
    Row row;
    row.panel = makeChild<QWidget>(m_rowsPanel);
    row.panel->setObjectName(QStringLiteral("singleExpression"));
    auto* line = makeChild<QHBoxLayout>(row.panel);
    line->setContentsMargins(0, 0, 0, 0);

    //: customExpression.Name
    row.nameLabel =
        rowLabel(row.panel, tr("Name") + QStringLiteral(" :"), QStringLiteral("nameLabel"));
    row.name = styledRowLabel(row.panel, expression.getName(), QStringLiteral("name"));
    row.name->setMinimumWidth(kNameWidth);
    row.name->setMaximumWidth(kNameMaximumWidth);
    //: customExpression.Symbol
    row.symbolLabel =
        rowLabel(row.panel, tr("Symbol") + QStringLiteral(" :"), QStringLiteral("symbolLabel"));
    row.symbol = styledRowLabel(row.panel, expression.getSymbol(), QStringLiteral("symbol"));
    row.symbol->setMinimumWidth(kSymbolWidth);
    row.symbol->setMaximumWidth(kSymbolMaximumWidth);
    //: customExpression.Units
    row.unitLabel =
        rowLabel(row.panel, tr("Units") + QStringLiteral(" :"), QStringLiteral("unitLabel"));
    // UnitSelector(expression.getType().getUnitGroup()): the type's group, which lives as long
    // as the process (FlightDataType); its choice is not listened to.
    const FlightDataType& type = expression.getType();
    row.unitSelector           = makeChild<UnitSelector>(row.panel, type.getUnitGroup());
    row.unitSelector->setObjectName(QStringLiteral("unitSelector"));
    row.unitSelector->setMinimumWidth(kUnitWidth);
    row.unitSelector->setMaximumWidth(kUnitMaximumWidth);

    //: customExpression.Units.but.ttip.MoveUp
    row.upButton =
        rowButton(row.panel, Icons::Id::UP, tr("Move expression up in calculation order"),
                  QStringLiteral("upButton"));
    //: customExpression.Units.but.ttip.MoveDown
    row.downButton =
        rowButton(row.panel, Icons::Id::DOWN, tr("Move expression down in calculation order"),
                  QStringLiteral("downButton"));
    //: customExpression.Units.but.ttip.Edit
    row.editButton = rowButton(row.panel, Icons::Id::EDIT_EDIT, tr("Edit this expression"),
                               QStringLiteral("editButton"));
    //: customExpression.Units.but.ttip.Delete
    row.deleteButton = rowButton(row.panel, Icons::Id::EDIT_DELETE, tr("Delete this expression"),
                                 QStringLiteral("deleteButton"));
    // Hidden on the first and the last row, keeping their room (MigLayout's hidemode 0).
    for (QPushButton* const button : {row.upButton, row.downButton})
    {
        QSizePolicy policy = button->sizePolicy();
        policy.setRetainSizeWhenHidden(true);
        button->setSizePolicy(policy);
    }
    row.upButton->setVisible(index != 0);
    row.downButton->setVisible(index + 1 != count);

    // nameLabel, name ("growx"), a filler, symbolLabel, symbol, a filler, unitLabel,
    // unitSelector, a filler ("growx"), then the buttons ("right").
    line->addWidget(row.nameLabel);
    line->addWidget(row.name, 1);
    line->addSpacing(kFillerWidth);
    line->addWidget(row.symbolLabel);
    line->addWidget(row.symbol);
    line->addSpacing(kFillerWidth);
    line->addWidget(row.unitLabel);
    line->addWidget(row.unitSelector);
    line->addStretch(1);
    line->addWidget(row.upButton);
    line->addWidget(row.downButton);
    line->addWidget(row.editButton);
    line->addWidget(row.deleteButton);

    connect(row.upButton, &QPushButton::clicked, this,
            guarded([this, index] { moveExpression(index, -1); }, panelContext()));
    connect(row.downButton, &QPushButton::clicked, this,
            guarded([this, index] { moveExpression(index, 1); }, panelContext()));
    connect(row.editButton, &QPushButton::clicked, this,
            guarded([this, index] { editExpression(index); }, panelContext()));
    connect(row.deleteButton, &QPushButton::clicked, this,
            guarded([this, index] { deleteExpression(index); }, panelContext()));

    // Above the stretch that keeps the rows at the top.
    m_rowsLayout->insertWidget(static_cast<int>(index), row.panel);
    m_rows.push_back(row);
}

void CustomExpressionPanel::updateColors()
{
    // Java's SingleExpression.updateColors(): UITheme's BACKGROUND, again at a theme change.
    const QColor background = ThemeColors::color(ThemeColors::Key::BACKGROUND, palette());
    for (const Row& shown : m_rows)
    {
        for (QLabel* const label : {shown.name, shown.symbol})
        {
            QPalette colors = label->palette();
            colors.setColor(QPalette::Window, background);
            label->setPalette(colors);
        }
    }
}

bool CustomExpressionPanel::isCurrentRow(std::size_t row) const
{
    const std::vector<CustomExpression>& expressions = m_document->getCustomExpressions();
    return row < m_shown.size() && row < expressions.size() && expressions[row] == m_shown[row];
}

void CustomExpressionPanel::newExpression()
{
    // The panel may go while the builder is open (its window closed meanwhile).
    const QPointer<CustomExpressionPanel> alive(this);
    const std::optional<CustomExpression> built =
        ExpressionBuilderDialog::createExpression(window(), *m_document);
    if (alive.isNull() || !built.has_value())
    {
        return;
    }
    // Java's addToDocument(): appended unless the list holds an equal expression.
    static_cast<void>(m_document->importCustomExpressions(std::span(&*built, 1)));
}

void CustomExpressionPanel::editExpression(std::size_t row)
{
    if (!isCurrentRow(row))
    {
        return;
    }
    // A copy: the rows may be made again while the builder is open.
    const CustomExpression                original = m_shown[row];
    const QPointer<CustomExpressionPanel> alive(this);
    std::optional<CustomExpression>       edited =
        ExpressionBuilderDialog::editExpression(window(), *m_document, original);
    if (alive.isNull() || !edited.has_value())
    {
        return;
    }
    // Java's builder edits the row's own object: the edited copy takes its place, while the list
    // still holds it there.
    std::vector<CustomExpression> expressions = m_document->getCustomExpressions();
    if (row >= expressions.size() || expressions[row] != original)
    {
        return;
    }
    expressions[row] = std::move(*edited);
    m_document->setCustomExpressions(std::move(expressions));
}

void CustomExpressionPanel::deleteExpression(std::size_t row)
{
    if (row >= m_shown.size())
    {
        return;
    }
    // Java's deleteExpression(): List.remove(Object), the first equal expression.
    const CustomExpression deleted = m_shown[row];
    m_document->removeCustomExpression(deleted);
}

void CustomExpressionPanel::moveExpression(std::size_t row, int move)
{
    if (row >= m_shown.size())
    {
        return;
    }
    // Java's moveExpression(): indexOf() (the first equal expression), then Collections.swap()
    // with its neighbour, nothing at an end of the list.
    std::vector<CustomExpression> expressions = m_document->getCustomExpressions();
    const auto                    found       = std::ranges::find(expressions, m_shown[row]);
    if (found == expressions.end())
    {
        return;
    }
    const std::ptrdiff_t index  = std::distance(expressions.begin(), found);
    const std::ptrdiff_t target = index + move;
    if (target < 0 || target >= std::ssize(expressions))
    {
        return;
    }
    std::swap(expressions[static_cast<std::size_t>(index)],
              expressions[static_cast<std::size_t>(target)]);
    m_document->setCustomExpressions(std::move(expressions));
}

void CustomExpressionPanel::importExpressions()
{
    UserPrompts::OpenFileRequest request;
    request.nameFilters = QStringList{importFilter()};
    // Java: fc.setCurrentDirectory(doc.getFile().getParentFile()) when the design has a file;
    // else JFileChooser's default, the user's home directory (the request's empty directory).
    if (const std::optional<std::filesystem::path>& file = m_document->getFile(); file.has_value())
    {
        request.directory = file->parent_path();
    }
    const QPointer<CustomExpressionPanel>            alive(this);
    const std::optional<UserPrompts::OpenFileAnswer> answer =
        m_services.prompts().askOpenFiles(window(), request);
    if (alive.isNull() || !answer.has_value() || answer->files.empty())
    {
        return;
    }
    const std::filesystem::path& chosen      = answer->files.front();
    const QString                displayName = QtStrings::fromPath(chosen.filename());

    // Java: GeneralRocketLoader(importFile).load(), every expression of it added; a
    // RocketLoadException only logged.
    std::optional<QString> failure;
    if (!canOpenForReading(chosen))
    {
        //: BasicFrame's text (not in messages.properties), as File > Open shows it
        failure = tr("File not found: %1").arg(displayName);
    }
    else
    {
        const Result<LoadedDocument> loaded = [this, &chosen] {
            const WaitCursor          wait;
            const GeneralRocketLoader loader(m_services.loadingContext());
            return loader.load(chosen);
        }();
        if (loaded.has_value())
        {
            // Copies of the other design's expressions, those the list does not hold yet
            // (OpenRocket bug 154, its core part: importCustomExpressions()).
            static_cast<void>(
                m_document->importCustomExpressions(loaded->document->getCustomExpressions()));
        }
        else
        {
            //: BasicFrame's text (not in messages.properties), as File > Open shows it
            failure = tr("Unable to open file '%1': %2")
                          .arg(displayName, QtStrings::fromUtf8(loaded.error().message));
        }
    }
    // Java: Application.getPreferences().setDefaultDirectory(fc.getCurrentDirectory()), after the
    // load whatever its outcome.
    m_services.preferences().setDefaultDirectory(answer->directory);
    if (failure.has_value())
    {
        showLoadFailure(*failure);
    }
}

void CustomExpressionPanel::showLoadFailure(const QString& line) const
{
    // OpenRocket bug 154, its GUI part: Java only logs "Error opening document to import
    // expressions from." (CustomExpressionPanel.java:145-147), and the user sees nothing happen.
    m_services.prompts().showMessage(window(), {.severity = UserPrompts::Severity::ERROR,
                                                //: BasicFrame's text (not in messages.properties)
                                                .title = tr("Error opening file"),
                                                .lines = QStringList{line}});
}

}  // namespace QtRocket::Gui

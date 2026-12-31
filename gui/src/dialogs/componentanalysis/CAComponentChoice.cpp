#include "QtRocket/gui/dialogs/componentanalysis/CAComponentChoice.h"

#include <algorithm>
#include <optional>
#include <utility>
#include <vector>

#include <QFont>
#include <QFrame>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSize>
#include <QString>
#include <QTextOption>
#include <QVBoxLayout>
#include <QWidget>
#include <Qt>

#include "QtRocket/componentanalysis/CADataType.h"
#include "QtRocket/gui/dialogs/componentanalysis/CAComponentChooser.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket::Gui
{

namespace
{

/// The scroll pane's preferred size: 200 x 60 in a plot row (CAPlotTypeSelector), 200 x 50 in
/// the export's table (CAExportPanel).
constexpr int    kNamesWidth         = 200;
constexpr int    kPlotRowNamesHeight = 60;
constexpr int    kExportNamesHeight  = 50;
constexpr double kNamesFontDecrease  = 1.0;

/// The names' area: a read-only text area that wraps at words (JTextArea: setEditable(false),
/// setLineWrap(true), setWrapStyleWord(true)) in its own scroll bars (the JScrollPane: vertical as
/// needed), a point smaller than the UI's font (prefs.getUIFontSize() - 1), of the preferred size
/// @p height.
class NamesArea final : public QPlainTextEdit
{
public:
    NamesArea(int height, QWidget* parent) : QPlainTextEdit(parent), m_height(height)
    {
        setObjectName(QStringLiteral("selectedComponentsLabel"));
        setReadOnly(true);
        setLineWrapMode(QPlainTextEdit::WidgetWidth);
        setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
        setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        QFont smaller = font();
        smaller.setPointSizeF(std::max(1.0, smaller.pointSizeF() - kNamesFontDecrease));
        setFont(smaller);
    }

    [[nodiscard]] QSize sizeHint() const override { return {kNamesWidth, m_height}; }

private:
    int m_height;
};

}  // namespace

CAComponentChoice::CAComponentChoice(Kind kind, const CAComponentChooser& chooser,
                                     const CADataType& type, std::vector<Uuid> components,
                                     QWidget* parent)
  : QWidget(parent),
    m_chooser(&chooser),
    m_type(&type),
    m_names(makeChild<NamesArea>(this,
                                 kind == Kind::PLOT_ROW ? kPlotRowNamesHeight : kExportNamesHeight))
{
    auto* layout = makeChild<QVBoxLayout>(this);
    layout->setContentsMargins(0, 0, 0, 0);
    if (kind == Kind::PLOT_ROW)
    {
        // CAPlotTypeSelector: MigLayout("ins 0"), the button ("spanx, wrap") above the scroll pane.
        setObjectName(QStringLiteral("componentSelectorPanel"));
        //: CAPlotTypeSelector.btn.SelectComponents
        m_button = makeChild<QPushButton>(this, tr("Select components"));
        m_button->setObjectName(QStringLiteral("selectComponentButton"));
        layout->addWidget(m_button, 0, Qt::AlignLeft);
        layout->addWidget(m_names);
    }
    else
    {
        // CAExportPanel.createExtraComponent(): the scroll pane ("growx, wrap") above the button
        // ("growx, wrap").
        //: CAExportPanel.btn.SelectComponents
        m_button = makeChild<QPushButton>(this, tr("Select components"));
        m_button->setObjectName(QStringLiteral("selectComponentsBtn"));
        layout->addWidget(m_names);
        layout->addWidget(m_button);
    }
    m_button->setAutoDefault(false);
    connect(m_button, &QPushButton::clicked, this,
            guarded([this] { chooseComponents(); }, QStringLiteral("Component analysis")));
    setChoice(type, std::move(components));
}

CAComponentChoice::~CAComponentChoice() = default;

void CAComponentChoice::setChoice(const CADataType& type, std::vector<Uuid> components)
{
    m_type       = &type;
    m_components = std::move(components);
    // updateSelectedComponentsLabel(): the names, and the same as the tooltip "in case the text is
    // too long".
    const QString names = m_chooser->names(m_components);
    m_names->setPlainText(names);
    m_names->setToolTip(QtStrings::plainToolTip(names));
}

void CAComponentChoice::chooseComponents()
{
    std::optional<std::vector<Uuid>> chosen = m_chooser->choose(window(), *m_type, m_components);
    if (!chosen.has_value())
    {
        return;
    }
    setChoice(*m_type, std::move(*chosen));
    Q_EMIT componentsChosen();
}

QString CAComponentChoice::namesText() const
{
    return m_names->toPlainText();
}

}  // namespace QtRocket::Gui

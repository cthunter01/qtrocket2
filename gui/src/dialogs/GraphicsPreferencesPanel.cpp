#include "QtRocket/gui/dialogs/GraphicsPreferencesPanel.h"

#include <optional>

#include <QButtonGroup>
#include <QFont>
#include <QGroupBox>
#include <QLineEdit>
#include <QPointer>
#include <QPushButton>
#include <QRadioButton>
#include <QString>
#include <QVBoxLayout>
#include <QWidget>
#include <Qt>

#include "QtRocket/gui/settings/DecalEditorPreferences.h"
#include "QtRocket/gui/util/EditorCommandLine.h"
#include "QtRocket/gui/util/FileNames.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/preferences/Preferences.h"

namespace QtRocket::Gui
{

namespace
{

/// A font that differs from the one it is set on in its weight only (the group's bold title:
/// GUIUtil.changeFontStyle(border, Font.BOLD), and its content as it is).
[[nodiscard]] QFont weightOnly(bool bold)
{
    QFont font;
    font.setBold(bold);
    return font;
}

/// What the reports of a failed slot name.
[[nodiscard]] QString context()
{
    return QStringLiteral("GraphicsPreferencesPanel");
}

}  // namespace

GraphicsPreferencesPanel::GraphicsPreferencesPanel(Preferences& preferences, UserPrompts& prompts,
                                                   QWidget* parent)
  : QWidget(parent),
    m_preferences(&preferences),
    m_prompts(&prompts),
    //: pref.dlg.lbl.DecalEditor
    m_editorGroup(makeChild<QGroupBox>(this, tr("Graphics Editor")))
{
    setObjectName(QStringLiteral("GraphicsPreferencesPanel"));
    // MigLayout("fillx"): the group "growx, span", at the top.
    auto* page = makeChild<QVBoxLayout>(this);
    m_editorGroup->setObjectName(QStringLiteral("editorPrefPanel"));
    m_editorGroup->setFont(weightOnly(true));
    auto* groupLayout = makeChild<QVBoxLayout>(m_editorGroup);
    auto* content     = makeChild<QWidget>(m_editorGroup);
    content->setFont(weightOnly(false));
    groupLayout->addWidget(content);
    auto* layout = makeChild<QVBoxLayout>(content);
    layout->setContentsMargins(0, 0, 0, 0);

    const bool isSet               = DecalEditorPreferences::isSet(preferences);
    const bool isSystem            = DecalEditorPreferences::isSystem(preferences);
    const bool commandLineSelected = isSet && !isSystem;

    auto* group = makeChild<QButtonGroup>(content);
    //: EditDecalDialog.lbl.prompt
    m_showPrompt = makeChild<QRadioButton>(content, tr("Show Prompt"));
    m_showPrompt->setObjectName(QStringLiteral("showPrompt"));
    m_showPrompt->setChecked(!isSet);
    group->addButton(m_showPrompt);
    layout->addWidget(m_showPrompt);
    //: EditDecalDialog.lbl.system
    m_systemRadio = makeChild<QRadioButton>(content, tr("Use Default Editor"));
    m_systemRadio->setObjectName(QStringLiteral("systemRadio"));
    m_systemRadio->setChecked(isSystem);
    group->addButton(m_systemRadio);
    layout->addWidget(m_systemRadio);
    //: EditDecalDialog.lbl.cmdline
    m_commandRadio = makeChild<QRadioButton>(content, tr("Command Line"));
    m_commandRadio->setObjectName(QStringLiteral("commandRadio"));
    m_commandRadio->setChecked(commandLineSelected);
    group->addButton(m_commandRadio);
    layout->addWidget(m_commandRadio);

    // The field ("growx, wrap"), with the stored command line when it is chosen.
    m_commandText = makeChild<QLineEdit>(
        content, commandLineSelected
                     ? DecalEditorPreferences::commandLine(preferences).value_or(QString())
                     : QString());
    m_commandText->setObjectName(QStringLiteral("commandText"));
    layout->addWidget(m_commandText);
    // The chooser ("wrap": as wide as its text).
    //: EditDecalDialog.btn.chooser
    m_chooser = makeChild<QPushButton>(content, tr("Select Graphics Editor Program"));
    m_chooser->setObjectName(QStringLiteral("chooser"));
    m_chooser->setAutoDefault(false);
    layout->addWidget(m_chooser, 0, Qt::AlignLeft);
    refreshCommandEnabled();

    page->addWidget(m_editorGroup);
    page->addStretch(1);

    // The listeners come after the initial state, as Java's: making the page stores nothing.
    connect(m_showPrompt, &QRadioButton::toggled, this,
            guarded(
                [this](bool checked) {
                    if (checked)
                    {
                        DecalEditorPreferences::clear(*m_preferences);
                    }
                },
                context()));
    connect(m_systemRadio, &QRadioButton::toggled, this,
            guarded(
                [this](bool checked) {
                    if (checked)
                    {
                        DecalEditorPreferences::set(*m_preferences, true, std::nullopt);
                    }
                },
                context()));
    connect(m_commandRadio, &QRadioButton::toggled, this,
            guarded([this] { refreshCommandEnabled(); }, context()));
    // Every change of the text stores it (Java's DocumentListener: insertUpdate, removeUpdate).
    connect(m_commandText, &QLineEdit::textChanged, this,
            guarded(
                [this](const QString& text) {
                    DecalEditorPreferences::set(*m_preferences, false, text);
                },
                context()));
    connect(m_chooser, &QPushButton::clicked, this, guarded([this] { chooseEditor(); }, context()));
}

GraphicsPreferencesPanel::~GraphicsPreferencesPanel() = default;

void GraphicsPreferencesPanel::chooseEditor()
{
    // GraphicsEditorChooser.chooseEditor(parentDialog): a JFileChooser of OPEN's default title and
    // filter, starting in determineInitialDirectory().
    UserPrompts::OpenFileRequest request;
    request.directory = EditorCommandLine::chooserDirectory(m_preferences->getDefaultDirectory());
    // The question runs an event loop, in which the page may go with its dialog.
    const QPointer<GraphicsPreferencesPanel>         self(this);
    UserPrompts* const                               prompts = m_prompts;
    const std::optional<UserPrompts::OpenFileAnswer> chosen  = prompts->askOpenFiles(this, request);
    if (self.isNull() || !chosen.has_value() || chosen->files.empty())
    {
        return;
    }
    const QString commandLine = EditorCommandLine::quoted(
        QtStrings::fromPath(FileNames::absoluteFile(chosen->files.front())));
    // commandText.setText(commandLine), which its listener stores, then
    // setDecalEditorPreference(false, commandLine) (the same again).
    m_commandText->setText(commandLine);
    DecalEditorPreferences::set(*m_preferences, false, commandLine);
}

void GraphicsPreferencesPanel::refreshCommandEnabled()
{
    const bool enabled = m_commandRadio->isChecked();
    m_commandText->setEnabled(enabled);
    m_chooser->setEnabled(enabled);
}

}  // namespace QtRocket::Gui

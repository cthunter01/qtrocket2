#include "QtRocket/gui/dialogs/GraphicsPreferencesPanel.h"

#include <array>
#include <cstddef>
#include <optional>

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QFont>
#include <QGridLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QPointer>
#include <QPushButton>
#include <QRadioButton>
#include <QString>
#include <QVBoxLayout>
#include <QVariant>
#include <QWidget>
#include <Qt>

#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/View3DPreferences.h"
#include "QtRocket/gui/settings/DecalEditorPreferences.h"
#include "QtRocket/gui/util/EditorCommandLine.h"
#include "QtRocket/gui/util/FileNames.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/util/View3DBackend.h"
#include "QtRocket/gui/widgets/NumberSpinBox.h"
#include "QtRocket/gui/widgets/StyledLabel.h"
#include "QtRocket/preferences/PreferenceKeys.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/util/BugError.h"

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

/// A check box of the 3D group with @p text, named @p name, @p checked, in @p row of @p grid
/// ("span 2, wrap").
[[nodiscard]] QCheckBox* addGlCheck(QGridLayout& grid, int row, const QString& text,
                                    const QString& name, bool checked)
{
    auto* box = makeChild<QCheckBox>(grid.parentWidget(), text);
    box->setObjectName(name);
    box->setChecked(checked);
    grid.addWidget(box, row, 0, 1, 2);
    return box;
}

/// The level of detail's items in the combo box's order (GraphicsQualitySettings.RenderQuality.
/// values()).
constexpr std::array kRenderQualities{RenderQuality::LOW, RenderQuality::MEDIUM,
                                      RenderQuality::HIGH};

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

    // MigLayout("fillx"): each group "growx, span", at the top.
    makeGlGroup();
    page->addWidget(m_editorGroup);
    page->addWidget(m_glGroup);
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
    connectGlGroup();
}

GraphicsPreferencesPanel::~GraphicsPreferencesPanel() = default;

QString GraphicsPreferencesPanel::renderQualityText(RenderQuality quality)
{
    switch (quality)
    {
        case RenderQuality::LOW:
            //: LevelOfDetail.LOW_QUALITY
            return tr("Low quality");
        case RenderQuality::MEDIUM:
            //: LevelOfDetail.NORMAL_QUALITY
            return tr("Normal quality");
        case RenderQuality::HIGH:
            //: LevelOfDetail.HIGH_QUALITY
            return tr("High quality");
    }
    QTROCKET_UNREACHABLE();
}

void GraphicsPreferencesPanel::makeGlGroup()
{
    // JPanel(MigLayout("fill, ins n n n", "[][grow]")) titled pref.dlg.opengl.lbl.title in bold.
    //: pref.dlg.opengl.lbl.title
    m_glGroup = makeChild<QGroupBox>(this, tr("3D Graphics"));
    m_glGroup->setObjectName(QStringLiteral("glPrefPanel"));
    m_glGroup->setFont(weightOnly(true));
    auto* groupLayout = makeChild<QVBoxLayout>(m_glGroup);
    auto* content     = makeChild<QWidget>(m_glGroup);
    content->setFont(weightOnly(false));
    groupLayout->addWidget(content);
    auto* grid = makeChild<QGridLayout>(content);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setHorizontalSpacing(kUnrelatedGap);
    grid->setColumnStretch(1, 1);
    const Preferences& preferences = *m_preferences;
    int                row         = 0;

    // StyledLabel(effect1, -2, ITALIC), "span 2, wrap".
    //: pref.dlg.lbl.effect1
    const QString note = tr("The effects will take place the next time you open a window.");
    m_effectNote =
        makeChild<StyledLabel>(content, note, kNoteSizeChange, StyledLabel::Style::ITALIC);
    m_effectNote->setObjectName(QStringLiteral("effectNote"));
    grid->addWidget(m_effectNote, row++, 0, 1, 2);
    //: pref.dlg.opengl.but.enableGL
    m_enableGl = addGlCheck(*grid, row++, tr("Enable 3D Graphics"), QStringLiteral("enableGL"),
                            View3DBackend::enabledInPreferences(preferences));

    // "Level of detail:" ("gapright unrel") and the combo box ("alignx left, wrap").
    //: pref.dlg.opengl.lbl.renderQuality
    m_qualityLabel = makeChild<QLabel>(content, tr("Level of detail:"));
    m_qualityLabel->setObjectName(QStringLiteral("renderQualityLabel"));
    grid->addWidget(m_qualityLabel, row, 0);
    m_quality = makeChild<QComboBox>(content);
    m_quality->setObjectName(QStringLiteral("renderQualityCombo"));
    for (const RenderQuality quality : kRenderQualities)
    {
        m_quality->addItem(renderQualityText(quality), QVariant(static_cast<int>(quality)));
    }
    m_quality->setCurrentIndex(
        static_cast<int>(View3DPreferences::getDefaultRenderQuality(preferences)));
    m_qualityLabel->setBuddy(m_quality);
    grid->addWidget(m_quality, row++, 1, Qt::AlignLeft);

    //: pref.dlg.opengl.but.enableMSAA
    m_enableMsaa =
        addGlCheck(*grid, row++, tr("Enable multisample anti-aliasing (MSAA)"),
                   QStringLiteral("enableMSAA"), View3DPreferences::isMsaaEnabled(preferences));
    // trans.get("pref.dlg.opengl.but.enableAA") + " (FXAA)".
    //: pref.dlg.opengl.but.enableAA
    m_enableFxaa = addGlCheck(*grid, row++, tr("Enable Anti-aliasing") + QStringLiteral(" (FXAA)"),
                              QStringLiteral("enableFXAA"),
                              View3DPreferences::isAntiAliasingEnabled(preferences));
    //: pref.dlg.opengl.but.enableShadows
    m_enableShadows =
        addGlCheck(*grid, row++, tr("Enable shadows"), QStringLiteral("enableShadows"),
                   View3DPreferences::isShadowsEnabled(preferences));
    //: pref.dlg.opengl.but.enableAO
    m_enableAmbientOcclusion = addGlCheck(
        *grid, row++, tr("Enable ambient occlusion"), QStringLiteral("enableAmbientOcclusion"),
        View3DPreferences::isAmbientOcclusionEnabled(preferences));
    m_reduceEffects =
        addGlCheck(*grid, row++,
                   //: pref.dlg.opengl.but.reduceEffectsDuringInteraction
                   tr("Disable shadows and post-processing during 3D interaction"),
                   QStringLiteral("reduceEffectsDuringInteraction"),
                   View3DPreferences::shouldReduceEffectsDuringInteraction(preferences));
    //: pref.dlg.opengl.but.enableRoughness
    m_enableRoughness =
        addGlCheck(*grid, row++, tr("Enable surface roughness"), QStringLiteral("enableRoughness"),
                   View3DPreferences::isRoughnessBumpEnabled(preferences));

    // "3D drag sensitivity:" ("gapright unrel") and the spinner ("alignx left, wrap").
    //: pref.dlg.opengl.lbl.dragSensitivity
    m_dragLabel = makeChild<QLabel>(content, tr("3D drag sensitivity:"));
    m_dragLabel->setObjectName(QStringLiteral("dragSensitivityLabel"));
    grid->addWidget(m_dragLabel, row, 0);
    m_drag = makeChild<NumberSpinBox>(content, shownDragSensitivity(), kMinimumDragSensitivity,
                                      kMaximumDragSensitivity, kDragSensitivityStep);
    m_drag->setObjectName(QStringLiteral("dragSensitivitySpinner"));
    m_dragLabel->setBuddy(m_drag);
    grid->addWidget(m_drag, row, 1, Qt::AlignLeft);

    refreshGlEnabled();
}

double GraphicsPreferencesPanel::shownDragSensitivity() const
{
    // (double) Figure3DPreferences.getDragRotationSensitivity(preferences): at least 0.05 (the
    // getter's rule), but without an upper bound.
    const auto stored =
        static_cast<double>(View3DPreferences::getDragRotationSensitivity(*m_preferences));
    // OpenRocket bug 124: Java's SpinnerNumberModel throws for a value above its maximum, and
    // the page, so the preferences dialog, cannot be made; shown at the maximum here, the stored
    // value left as it is until the user changes it. (The stored value is never NaN: the getter
    // gives 1 for it.)
    return stored > kMaximumDragSensitivity ? kMaximumDragSensitivity : stored;
}

void GraphicsPreferencesPanel::connectGlGroup()
{
    // Each control stores its key at once (Java's action and change listeners).
    connect(m_enableGl, &QCheckBox::toggled, this,
            guarded([this] { refreshGlEnabled(); }, context()));
    connect(m_enableGl, &QCheckBox::clicked, this,
            guarded(
                [this](bool checked) {
                    m_preferences->putBoolean(PreferenceKeys::kOpenglEnabled, checked);
                },
                context()));
    // Every choice, also of the item shown (Java's combo box fires its action every time).
    connect(m_quality, &QComboBox::activated, this,
            guarded(
                [this](int index) {
                    if (index >= 0)
                    {
                        View3DPreferences::setDefaultRenderQuality(
                            *m_preferences, kRenderQualities.at(static_cast<std::size_t>(index)));
                    }
                },
                context()));
    const auto storeOnClick = [this](QCheckBox* box, void (*store)(Preferences&, bool)) {
        connect(
            box, &QCheckBox::clicked, this,
            guarded([this, store](bool checked) { store(*m_preferences, checked); }, context()));
    };
    storeOnClick(m_enableMsaa, &View3DPreferences::setMsaaEnabled);
    storeOnClick(m_enableFxaa, &View3DPreferences::setAntiAliasingEnabled);
    storeOnClick(m_enableShadows, &View3DPreferences::setShadowsEnabled);
    storeOnClick(m_enableAmbientOcclusion, &View3DPreferences::setAmbientOcclusionEnabled);
    storeOnClick(m_reduceEffects, &View3DPreferences::setReduceEffectsDuringInteraction);
    storeOnClick(m_enableRoughness, &View3DPreferences::setRoughnessBumpEnabled);
    // The spinner's stateChanged(): its value as a float, stored, then to the open 3D views; a
    // late commit after release() neither (the dialog's session has ended).
    connect(m_drag, &NumberSpinBox::valueChanged, this,
            guarded(
                [this](double value) {
                    if (m_released)
                    {
                        return;
                    }
                    const auto sensitivity = static_cast<float>(value);
                    View3DPreferences::setDragRotationSensitivity(*m_preferences, sensitivity);
                    Q_EMIT dragSensitivityChanged(sensitivity);
                },
                context()));
}

bool GraphicsPreferencesPanel::commitEdits()
{
    return !m_released && m_drag->commitEdit();
}

void GraphicsPreferencesPanel::release() noexcept
{
    m_released = true;
}

void GraphicsPreferencesPanel::refreshGlEnabled()
{
    // enableGLModel.addEnableComponent(): not the labels, nor the note.
    const bool enabled = m_enableGl->isChecked();
    for (QWidget* const widget : std::array<QWidget*, 8>{
             m_quality, m_enableMsaa, m_enableFxaa, m_enableShadows, m_enableAmbientOcclusion,
             m_reduceEffects, m_enableRoughness, m_drag})
    {
        widget->setEnabled(enabled);
    }
}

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

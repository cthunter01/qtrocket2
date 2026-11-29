#include "QtRocket/gui/configdialog/AppearancePanel.h"

#include <array>
#include <cstddef>
#include <initializer_list>
#include <memory>
#include <numbers>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include <QColor>
#include <QComboBox>
#include <QDialog>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLayout>
#include <QMargins>
#include <QObject>
#include <QPointer>
#include <QPushButton>
#include <QString>
#include <QStringList>
#include <QTabWidget>
#include <QVBoxLayout>
#include <QWidget>
#include <Qt>

#include "QtRocket/document/DecalImage.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/binding/AppearanceEditing.h"
#include "QtRocket/gui/binding/BindingContext.h"
#include "QtRocket/gui/binding/BoolBinding.h"
#include "QtRocket/gui/binding/ColorBinding.h"
#include "QtRocket/gui/binding/ComponentSelection.h"
#include "QtRocket/gui/binding/DoubleBinding.h"
#include "QtRocket/gui/binding/EnumBinding.h"
#include "QtRocket/gui/binding/ObjectSelection.h"
#include "QtRocket/gui/binding/PropertySource.h"
#include "QtRocket/gui/binding/SliderMapping.h"
#include "QtRocket/gui/configdialog/DecalFileActions.h"
#include "QtRocket/gui/configdialog/HexColorField.h"
#include "QtRocket/gui/settings/DecalEditorPreferences.h"
#include "QtRocket/gui/tree/ComponentLimits.h"
#include "QtRocket/gui/util/ColorConversion.h"
#include "QtRocket/gui/util/DecalEditor.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/Icons.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/TextureCreationService.h"
#include "QtRocket/gui/widgets/BindingScope.h"
#include "QtRocket/gui/widgets/BoolCheckBox.h"
#include "QtRocket/gui/widgets/ColorChooserButton.h"
#include "QtRocket/gui/widgets/DecalListModel.h"
#include "QtRocket/gui/widgets/EnumComboBox.h"
#include "QtRocket/gui/widgets/TextureComboBox.h"
#include "QtRocket/gui/widgets/TextureUnit.h"
#include "QtRocket/gui/widgets/UnitSelector.h"
#include "QtRocket/gui/widgets/UnitSpinBox.h"
#include "QtRocket/gui/widgets/ValueSlider.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/rocket/AppearanceBuilder.h"
#include "QtRocket/rocket/ComponentChangeEvent.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/Decal.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/LineStyle.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket::Gui
{

namespace
{

using Side = AppearanceEditing::Side;

/// MigLayout's unrelated gap ("gapleft unrel"), as the other panels take it: not a style's
/// metric, which a style that spaces by the kinds of the widgets (macOS's) gives as -1.
constexpr int kUnrelatedGap = 12;

/// The index of @p side in the panel's arrays.
[[nodiscard]] std::size_t indexOf(Side side) noexcept
{
    return side == Side::OUTSIDE ? 0 : 1;
}

/// "Use default style" of every selected component (AppearancePanel.java:348-361): ticked while it
/// has no colour of its own; ticked, no colour and no line style; unticked, its class's default
/// colour and line style from @p preferences (QtRocket's rule of the figure, C20).
[[nodiscard]] BoolSource defaultStyleSource(const Preferences& preferences)
{
    return BoolSource::of<RocketComponent>({
        .get = [](const RocketComponent& component) { return !component.getColor().has_value(); },
        .set =
            [&preferences](RocketComponent& component, const bool& useDefault) {
                if (useDefault)
                {
                    component.setColor(std::nullopt);
                    component.setLineStyle(std::nullopt);
                    return;
                }
                const std::span<const std::string_view> chain =
                    componentClassChain(component.kind());
                component.setColor(preferences.getDefaultColor(chain));
                component.setLineStyle(preferences.getDefaultLineStyle(chain));
            },
    });
}

/// A component's line style, nullopt for the default style (Java: EnumModel(c, "LineStyle")).
[[nodiscard]] NullableEnumSource<LineStyle> lineStyleSource()
{
    return NullableEnumSource<LineStyle>::of<RocketComponent>({
        .get = [](const RocketComponent& component) { return component.getLineStyle(); },
        .set = [](RocketComponent&                component,
                  const std::optional<LineStyle>& style) { component.setLineStyle(style); },
    });
}

/// A QLabel of @p text, a child of @p parent.
[[nodiscard]] QLabel* labelOf(QWidget& parent, const QString& text)
{
    return makeChild<QLabel>(&parent, text);
}

/// A spin box of @p binding named @p property, a child of @p parent.
[[nodiscard]] UnitSpinBox* spinBoxOf(QWidget& parent, const std::shared_ptr<DoubleBinding>& binding,
                                     const QString& property)
{
    auto* spin = makeChild<UnitSpinBox>(&parent, binding);
    spin->setObjectName(property);
    return spin;
}

/// Lays @p widgets, children of @p cell, out in a row without margins, then a stretch.
void addInRow(QWidget& cell, std::initializer_list<QWidget*> widgets)
{
    auto* row = makeChild<QHBoxLayout>(&cell);
    row->setContentsMargins(0, 0, 0, 0);
    for (QWidget* const widget : widgets)
    {
        row->addWidget(widget);
    }
    row->addStretch(1);
}

/// A row of widgets without margins, a child of @p parent.
[[nodiscard]] QHBoxLayout* rowOf(QWidget& row)
{
    auto* layout = makeChild<QHBoxLayout>(&row);
    layout->setContentsMargins(0, 0, 0, 0);
    return layout;
}

}  // namespace

AppearancePanel::AppearancePanel(OpenRocketDocument& document, const GuiServices& services,
                                 BindingScope& scope, QWidget* parent)
  : QWidget(parent), m_document(&document), m_services(services), m_scope(&scope)
{
    const std::shared_ptr<ComponentSelection>& selection = scope.selection();
    if (selection == nullptr || !selection->isValid())
    {
        bug("The Appearance tab needs a valid selection");
    }
    m_mainKind         = selection->getMain().kind();
    m_editing          = std::make_unique<AppearanceEditing>(selection);
    m_editingSelection = scope.keepContext(ObjectSelection::make<AppearanceEditing>(*m_editing));

    m_layout = makeChild<QVBoxLayout>(this);
    addFigureStyle(*m_layout);
    addAppearance(*m_layout);
    m_layout->addStretch(1);
}

AppearancePanel::~AppearancePanel()
{
    // The model ends before the widgets over it go (they are destroyed after this body).
    release();
}

// ------------------------------------------------------------------------- 2D Figure Style

void AppearancePanel::addFigureStyle(QVBoxLayout& layout)
{
    //: AppearanceCfg.TitledBorder.2DFigureStyle
    m_figureStyle = makeChild<QGroupBox>(this, tr("2D Figure Style"));
    m_figureStyle->setObjectName(QStringLiteral("figureStylePanel"));
    layout.addWidget(m_figureStyle);
    auto* grid = makeChild<QGridLayout>(m_figureStyle);
    grid->setColumnStretch(1, 1);
    grid->setColumnStretch(3, 1);

    const std::shared_ptr<ComponentSelection>& selection = m_scope->selection();
    m_colorDefault                                       = makeChild<BoolCheckBox>(
        m_figureStyle,
        m_scope->make<BoolBinding>(selection, defaultStyleSource(m_services.preferences())),
        //: RocketCompCfg.checkbox.Usedefaultcolor
        tr("Use default style"));
    m_colorDefault->setObjectName(QStringLiteral("colorDefault"));
    grid->addWidget(m_colorDefault, 0, 0, 1, 2);

    addFigureColor(*grid);

    //: RocketCompCfg.but.Saveasdefstyle
    m_saveAsDefault = makeChild<QPushButton>(m_figureStyle, tr("Save as default style"));
    m_saveAsDefault->setObjectName(QStringLiteral("saveAsDefault"));
    m_saveAsDefault->setAutoDefault(false);
    grid->addWidget(m_saveAsDefault, 0, 2, 1, 2, Qt::AlignLeft);
    connect(m_saveAsDefault, &QPushButton::clicked, this,
            guarded([this] { saveAsDefaultStyle(); }, QStringLiteral("saveAsDefault")));

    //: RocketCompCfg.lbl.Complinestyle
    m_lineStyleLabel = labelOf(*m_figureStyle, tr("Component line style:"));
    grid->addWidget(m_lineStyleLabel, 1, 2);
    m_lineStyle = makeChild<EnumComboBox>(
        m_figureStyle,
        m_scope->make<EnumBinding<LineStyle>>(selection, lineStyleSource(),
                                              std::span<const LineStyle>(kAllLineStyles)),
        //: LineStyle.Defaultstyle
        tr("Default style"));
    m_lineStyle->setObjectName(QStringLiteral("LineStyle"));
    grid->addWidget(m_lineStyle, 1, 3);

    // Disabled while the default style is used (Java: fDefault.addEnableComponent(.., false)).
    for (QWidget* const follower :
         std::array<QWidget*, 4>{m_figureColor, m_figureHex, m_saveAsDefault, m_lineStyle})
    {
        m_colorDefault->addEnableFollower(*follower, false);
    }
    // Java's order list: the box, the colour, its text, Save as default style, the line style.
    QWidget::setTabOrder(m_colorDefault, m_figureColor);
    QWidget::setTabOrder(m_figureColor, m_figureHex);
    QWidget::setTabOrder(m_figureHex, m_saveAsDefault);
    QWidget::setTabOrder(m_saveAsDefault, m_lineStyle);
}

void AppearancePanel::saveAsDefaultStyle()
{
    const std::shared_ptr<ComponentSelection>& selection = m_scope->selection();
    if (selection == nullptr || !selection->isValid())
    {
        return;
    }
    // Java: the main component's colour and line style become its class's defaults, then every
    // selected component loses its own (setColor(null) and setLineStyle(null) forwarded to them).
    const RocketComponent&         main        = selection->getMain();
    const std::optional<Color>     color       = main.getColor();
    const std::optional<LineStyle> style       = main.getLineStyle();
    Preferences&                   preferences = m_services.preferences();
    if (color.has_value())
    {
        preferences.setDefaultColor(className(main.kind()), *color);
    }
    if (style.has_value())
    {
        preferences.setDefaultLineStyle(className(main.kind()), *style);
    }
    if (!color.has_value() && !style.has_value())
    {
        return;
    }
    const bool clearColor = color.has_value();
    const bool clearStyle = style.has_value();
    selection->applyToEach([clearColor, clearStyle](RocketComponent& component) {
        if (clearColor)
        {
            component.setColor(std::nullopt);
        }
        if (clearStyle)
        {
            component.setLineStyle(std::nullopt);
        }
    });
}

void AppearancePanel::addFigureColor(QGridLayout& grid)
{
    //: RocketCompCfg.lbl.Componentcolor
    m_figureColorLabel = labelOf(*m_figureStyle, tr("Component color:"));
    grid.addWidget(m_figureColorLabel, 1, 0);
    auto* colorPanel = makeChild<QWidget>(m_figureStyle);
    auto* row        = rowOf(*colorPanel);
    m_figureColorBinding =
        m_scope->make<ColorBinding>(m_scope->selection(), componentColorSource());
    // The button: the main component's colour, or its class's default (Java: getDefaultColor()).
    m_figureColor = makeChild<ColorChooserButton>(
        colorPanel,
        ColorConversion::toQColor(m_figureColorBinding->value().value_or(defaultFigureColor())),
        m_services.prompts());
    m_figureColor->setObjectName(QStringLiteral("figureColorButton"));
    row->addWidget(m_figureColor);
    // The text: the component's own colour when the tab opens, nothing for none (Java:
    // toHexColor(c.getColor())).
    m_figureHex = makeChild<HexColorField>(colorPanel);
    m_figureHex->setObjectName(QStringLiteral("figureColorHexField"));
    m_figureHex->showColor(m_figureColorBinding->value());
    row->addWidget(m_figureHex);
    row->addStretch(1);
    grid.addWidget(colorPanel, 1, 1);

    // OpenRocket bug 56, fixed: only the user's choice writes, never a refresh.
    connect(m_figureColor, &ColorChooserButton::colorChosen, this,
            guarded(
                [this](const QColor& color) {
                    m_figureColorBinding->setColor(ColorConversion::fromQColor(color));
                },
                QStringLiteral("figureColorButton")));
    connect(m_figureHex, &HexColorField::colorTyped, this,
            guarded([this](const Color& color) { m_figureColorBinding->setColor(color); },
                    QStringLiteral("figureColorHexField")));
    // Java's change listener of the main component, which is the rocket's: after every event of
    // the rocket the colour or the class's default (AppearancePanel.java:303-313). A refresh of
    // the bindings without an event (a write that changed nothing) shows nothing new, as in Java.
    m_scope->keepConnection(m_document->getRocket().addComponentChangeListener(
        [this](const ComponentChangeEvent& event) {
            if (!event.isTreeChange() && !event.isUndoChange())
            {
                refreshFigureColor();
            }
        }));
}

void AppearancePanel::refreshFigureColor()
{
    const std::shared_ptr<ComponentSelection>& selection = m_scope->selection();
    if (selection == nullptr || !selection->isValid())
    {
        return;
    }
    const Color shown = selection->getMain().getColor().value_or(defaultFigureColor());
    m_figureColor->setSelectedColor(ColorConversion::toQColor(shown));
    m_figureHex->showColor(shown);
}

Color AppearancePanel::defaultFigureColor() const
{
    return m_services.preferences().getDefaultColor(componentClassChain(m_mainKind));
}

// --------------------------------------------------------------------------- 3D Appearance

void AppearancePanel::addAppearance(QVBoxLayout& layout)
{
    //: AppearanceCfg.TitledBorder.3DAppearance
    m_appearance = makeChild<QGroupBox>(this, tr("3D Appearance"));
    m_appearance->setObjectName(QStringLiteral("appearancePanel3D"));
    layout.addWidget(m_appearance);
    m_appearanceGrid = makeChild<QGridLayout>(m_appearance);
    m_appearanceGrid->setColumnStretch(1, 1);
    m_appearanceGrid->setColumnStretch(3, 1);

    if (!m_editing->hasInside())
    {
        makeSection(Side::OUTSIDE, *m_appearance);
        QWidget* const outside = m_sections[0].panel;
        outside->layout()->setContentsMargins(0, 0, 0, 0);
        m_appearanceGrid->addWidget(outside, 0, 0, 1, 4);
        return;
    }
    addInsideFlags(*m_appearanceGrid);
    m_sideTabs = makeChild<QTabWidget>(m_appearance);
    m_sideTabs->setObjectName(QStringLiteral("outsideInsidePane"));
    makeSection(Side::OUTSIDE, *m_appearance);
    makeSection(Side::INSIDE, *m_sideTabs);
    const int inside = m_sideTabs->addTab(m_sections[1].panel, sideTitle(Side::INSIDE));
    // Java's literal tooltips (they are not in messages.properties).
    m_sideTabs->setTabToolTip(inside, QStringLiteral("Inside Tool Tip"));
    m_sideTabs->hide();
    arrangeSections(false);
    // A change of the box shows or hides the tabs and fits the dialog (Java: parent.pack()).
    m_scope->keepConnection(
        m_customInside->binding()->addChangeListener([this] { arrangeSections(true); }));
}

QString AppearancePanel::sideTitle(Side side) const
{
    // A fin set's sides are its left and right ones (Java: c instanceof FinSet).
    if (isFinSet(m_mainKind))
    {
        //: RocketCompCfg.tab.LeftSide
        const QString left = tr("Left Side");
        //: RocketCompCfg.tab.RightSide
        const QString right = tr("Right Side");
        return side == Side::OUTSIDE ? left : right;
    }
    //: RocketCompCfg.tab.Outside
    const QString outside = tr("Outside");
    //: RocketCompCfg.tab.Inside
    const QString inside = tr("Inside");
    return side == Side::OUTSIDE ? outside : inside;
}

void AppearancePanel::addInsideFlags(QGridLayout& grid)
{
    const bool finSet = isFinSet(m_mainKind);
    //: AppearanceCfg.lbl.separateLeftSideRightSide
    const QString sides = tr("Use separate appearance for left and right side(s)");
    //: AppearanceCfg.lbl.ttip.separateLeftSideRightSide
    const QString sidesTip = tr("Use a separate appearance for left and right side(s)");
    //: AppearanceCfg.lbl.separateInsideOutside
    const QString insideOutside = tr("Use separate appearance for outside and inside");
    //: AppearanceCfg.lbl.ttip.separateInsideOutside
    const QString insideOutsideTip = tr("Use a separate appearance for outside and inside");
    m_customInside                 = makeChild<BoolCheckBox>(
        m_appearance,
        m_scope->make<BoolBinding>(m_editingSelection,
                                   AppearanceEditing::separateInsideOutsideSource()),
        finSet ? sides : insideOutside);
    m_customInside->setObjectName(QStringLiteral("customInside"));
    m_customInside->setToolTip(finSet ? sidesTip : insideOutsideTip);
    grid.addWidget(m_customInside, 0, 0, 1, 2);

    //: AppearanceCfg.lbl.ttip.AppearanceEdges
    const QString edgesTip = tr("Select the appearance that should be used for the edges");
    //: AppearanceCfg.lbl.AppearanceEdges
    m_edgesText = labelOf(*m_appearance, tr("Appearance for edges:"));
    m_edgesText->setObjectName(QStringLiteral("edgesText"));
    m_edgesText->setToolTip(edgesTip);
    grid.addWidget(m_edgesText, 0, 2);
    m_edgesCombo = makeChild<QComboBox>(m_appearance);
    m_edgesCombo->setObjectName(QStringLiteral("edgesComboBox"));
    m_edgesCombo->addItems(QStringList{sideTitle(Side::OUTSIDE), sideTitle(Side::INSIDE)});
    m_edgesCombo->setToolTip(edgesTip);
    grid.addWidget(m_edgesCombo, 0, 3, Qt::AlignLeft);

    // The label is enabled while the sides are separate; the combo box follows its binding,
    // enabled then too (AppearanceEditing::edgesSameAsInsideSource()).
    m_customInside->addEnableFollower(*m_edgesText, true);
    m_edgesBinding = m_scope->make<BoolBinding>(m_editingSelection,
                                                AppearanceEditing::edgesSameAsInsideSource());
    m_scope->keepConnection(m_edgesBinding->addChangeListener([this] { refreshEdges(); }));
    connect(m_edgesCombo, &QComboBox::activated, this,
            guarded([this](int index) { edgesChosen(index); }, QStringLiteral("edgesComboBox")));
    refreshEdges();
}

void AppearancePanel::edgesChosen(int index)
{
    // Java: the item chosen, Inside (or Right Side) for the inside appearance, written on every
    // choice, the item shown too (the combo box's action listener): InsideColorComponentHandler.
    // setEdgesSameAsInside() gives the main component's flag to every selected component also when
    // its own is unchanged. So not BoolBinding::setChecked(), which skips the value it holds.
    // A listener of the write's event may close the dialog (the panel and its model go): the
    // selection is held for the call, and the panel checked after it.
    const QPointer<AppearancePanel>        alive(this);
    const std::shared_ptr<ObjectSelection> selection = m_editingSelection;
    if (index >= 0 && selection->isValid() && m_editing->isValid() && m_edgesBinding->isEnabled())
    {
        const bool inside = index == 1;
        selection->apply<AppearanceEditing>(
            [inside](AppearanceEditing& editing) { editing.setEdgesSameAsInside(inside); });
    }
    if (!alive.isNull())
    {
        refreshEdges();
    }
}

void AppearancePanel::refreshEdges()
{
    if (m_edgesCombo == nullptr || m_edgesBinding == nullptr)
    {
        return;
    }
    m_edgesCombo->setCurrentIndex(m_edgesBinding->value() ? 1 : 0);
    m_edgesCombo->setEnabled(m_edgesBinding->isEnabled());
}

void AppearancePanel::arrangeSections(bool pack)
{
    if (m_sideTabs == nullptr)
    {
        return;
    }
    const bool     separate = m_customInside->binding()->value();
    QWidget* const outside  = m_sections[0].panel;
    if (m_arranged && separate == m_tabsShown)
    {
        return;
    }
    m_arranged = true;
    if (separate)
    {
        // The outside section moves into the tabs, in front (Java: insertTab(.., 0) and
        // setSelectedIndex(0)), with the margins of a page (Java: its layout "fill").
        m_appearanceGrid->removeWidget(outside);
        outside->layout()->setContentsMargins(m_pageMargins);
        const int index = m_sideTabs->insertTab(0, outside, sideTitle(Side::OUTSIDE));
        m_sideTabs->setTabToolTip(index, QStringLiteral("Outside Tool Tip"));
        m_sideTabs->setCurrentIndex(0);
        m_appearanceGrid->addWidget(m_sideTabs, 1, 0, 1, 4);
        m_sideTabs->show();
    }
    else
    {
        // The outside section alone in place of the tabs, without margins (Java: "fill, ins 0").
        if (const int index = m_sideTabs->indexOf(outside); index >= 0)
        {
            m_sideTabs->removeTab(index);
        }
        m_appearanceGrid->removeWidget(m_sideTabs);
        m_sideTabs->hide();
        outside->setParent(m_appearance);
        outside->layout()->setContentsMargins(0, 0, 0, 0);
        m_appearanceGrid->addWidget(outside, 1, 0, 1, 4);
    }
    outside->show();
    m_tabsShown = separate;
    if (pack)
    {
        packDialog();
    }
}

void AppearancePanel::packDialog()
{
    // Java: parent.pack() of the dialog, else updateUI() of the panel.
    auto* const dialog = qobject_cast<QDialog*>(window());
    if (dialog == nullptr)
    {
        updateGeometry();
        return;
    }
    if (QLayout* const top = dialog->layout(); top != nullptr)
    {
        top->activate();
    }
    dialog->resize(dialog->sizeHint());
}

// --------------------------------------------------------------------------- the sections

bool AppearancePanel::hasSection(Side side) const noexcept
{
    return m_hasSection.at(indexOf(side));
}

const AppearancePanel::Section& AppearancePanel::section(Side side) const
{
    if (!hasSection(side))
    {
        bug("The Appearance tab has no inside section");
    }
    return m_sections.at(indexOf(side));
}

AppearancePanel::Section& AppearancePanel::sectionOf(Side side)
{
    return m_sections.at(indexOf(side));
}

void AppearancePanel::makeSection(Side side, QWidget& parent)
{
    Section& section               = sectionOf(side);
    m_hasSection.at(indexOf(side)) = true;
    section.panel                  = makeChild<QWidget>(&parent);
    section.panel->setObjectName(side == Side::OUTSIDE ? QStringLiteral("outsidePanel")
                                                       : QStringLiteral("insidePanel"));
    auto* grid = makeChild<QGridLayout>(section.panel);
    grid->setColumnStretch(1, 1);
    grid->setColumnStretch(3, 1);
    m_pageMargins = grid->contentsMargins();

    // The texture combo box before "Use default appearance": its model hears of a change of the
    // model before the box's followers (the Delete button's rule, connectSection()).
    addTextureRow(side, section, *grid);
    section.useDefault = makeChild<BoolCheckBox>(
        section.panel,
        m_scope->make<BoolBinding>(m_editingSelection, AppearanceEditing::useDefaultSource(side)),
        //: AppearanceCfg.lbl.Usedefault
        tr("Use default appearance"));
    section.useDefault->setObjectName(QStringLiteral("materialDefault"));
    grid->addWidget(section.useDefault, 0, 0, 1, 4);
    addPaintRow(side, section, *grid);
    addNumberRows(side, section, *grid);
    connectSection(side, section);
    orderSectionFocus(section);
}

void AppearancePanel::addTextureRow(Side side, Section& section, QGridLayout& grid)
{
    QWidget& panel = *section.panel;
    //: AppearanceCfg.lbl.Texture
    section.labels[0] = labelOf(panel, tr("Texture:"));
    grid.addWidget(section.labels[0], 1, 0, Qt::AlignTop);
    auto* row       = makeChild<QWidget>(&panel);
    auto* rowLayout = rowOf(*row);
    section.texture = makeChild<TextureComboBox>(row, *m_document, m_editingSelection, side);
    section.texture->setObjectName(QStringLiteral("textureDropDown"));
    rowLayout->addWidget(section.texture, 1, Qt::AlignTop);

    auto* buttons       = makeChild<QWidget>(row);
    auto* buttonsLayout = rowOf(*buttons);
    section.selectFile  = makeChild<QPushButton>(buttons, Icons::icon(Icons::Id::IMAGE_OPEN),
                                                 //: DecalModel.lbl.choose
                                                 tr("Select file"));
    section.selectFile->setObjectName(QStringLiteral("chooseTextureBtn"));
    buttonsLayout->addWidget(section.selectFile);

    section.edit = makeChild<QPushButton>(buttons);
    section.edit->setObjectName(QStringLiteral("editBtn"));
    section.edit->setIcon(Icons::icon(Icons::Id::IMAGE_EDIT));
    //: AppearanceCfg.but.edit
    section.edit->setToolTip(tr("Edit"));
    buttonsLayout->addWidget(section.edit);

    section.createTexture = makeChild<QPushButton>(buttons);
    section.createTexture->setObjectName(QStringLiteral("createTextureBtn"));
    section.createTexture->setIcon(Icons::icon(Icons::Id::IMAGE_NEW));
    buttonsLayout->addWidget(section.createTexture);

    section.deleteTexture = makeChild<QPushButton>(buttons);
    section.deleteTexture->setObjectName(QStringLiteral("deleteTextureBtn"));
    section.deleteTexture->setIcon(Icons::icon(Icons::Id::EDIT_DELETE));
    //: DecalModel.but.delete
    section.deleteTexture->setToolTip(tr("Delete"));
    // Java: gapleft unrel.
    buttonsLayout->addSpacing(kUnrelatedGap);
    buttonsLayout->addWidget(section.deleteTexture);
    for (QPushButton* const button : std::array<QPushButton*, 4>{
             section.selectFile, section.edit, section.createTexture, section.deleteTexture})
    {
        button->setAutoDefault(false);
    }
    rowLayout->addWidget(buttons, 0, Qt::AlignTop);
    grid.addWidget(row, 1, 1, 1, 3);
}

void AppearancePanel::addPaintRow(Side side, Section& section, QGridLayout& grid)
{
    QWidget& panel = *section.panel;
    //: AppearanceCfg.lbl.color.Color
    section.labels[1] = labelOf(panel, tr("Color:"));
    grid.addWidget(section.labels[1], 2, 0);
    auto*                               colorPanel = makeChild<QWidget>(&panel);
    auto*                               row        = rowOf(*colorPanel);
    const std::shared_ptr<ColorBinding> paint =
        m_scope->make<ColorBinding>(m_editingSelection, AppearanceEditing::paintSource(side));
    m_paintBindings.at(indexOf(side)) = paint;
    const Color shown = paint->value().value_or(m_editing->builder(side).getPaint());
    section.paint     = makeChild<ColorChooserButton>(colorPanel, ColorConversion::toQColor(shown),
                                                      m_services.prompts());
    section.paint->setObjectName(QStringLiteral("colorButton"));
    row->addWidget(section.paint);
    section.paintHex = makeChild<HexColorField>(colorPanel);
    section.paintHex->setObjectName(QStringLiteral("colorHexField"));
    section.paintHex->showColor(shown);
    row->addWidget(section.paintHex);
    row->addStretch(1);
    grid.addWidget(colorPanel, 2, 1);

    // OpenRocket bug 56, fixed (as for the 2D colour): only the user's choice writes.
    connect(
        section.paint, &ColorChooserButton::colorChosen, this,
        guarded(
            [paint](const QColor& color) { paint->setColor(ColorConversion::fromQColor(color)); },
            QStringLiteral("colorButton")));
    connect(section.paintHex, &HexColorField::colorTyped, this,
            guarded([paint](const Color& color) { paint->setColor(color); },
                    QStringLiteral("colorHexField")));
    // Java's change listener of the builder: the button and the text show the paint again.
    ColorChooserButton* const button = section.paint;
    HexColorField* const      hex    = section.paintHex;
    m_scope->keepConnection(paint->addChangeListener([paint, button, hex] {
        if (const std::optional<Color>& color = paint->value(); color.has_value())
        {
            button->setSelectedColor(ColorConversion::toQColor(*color));
            hex->showColor(color);
        }
    }));
}

void AppearancePanel::addNumberRows(Side side, Section& section, QGridLayout& grid)
{
    QWidget&                     panel    = *section.panel;
    const UnitGroup&             texture  = TextureUnit::group();
    const UnitGroup&             relative = unitGroup(UnitGroupId::RELATIVE);
    const DoubleBinding::Options zeroToOne{.min = 0.0, .max = 1.0};

    // "Scale:" x and y (Java: TEXTURE_UNIT, no bounds).
    //: AppearanceCfg.lbl.texture.scale
    section.labels[2] = labelOf(panel, tr("Scale:"));
    grid.addWidget(section.labels[2], 2, 2);
    auto* scale       = makeChild<QWidget>(&panel);
    section.labels[3] = labelOf(*scale, QStringLiteral("x:"));
    section.scaleX = spinBoxOf(*scale, number(AppearanceEditing::scaleXSource(side), texture, {}),
                               QStringLiteral("ScaleX"));
    section.labels[4] = labelOf(*scale, QStringLiteral("y:"));
    section.scaleY = spinBoxOf(*scale, number(AppearanceEditing::scaleYSource(side), texture, {}),
                               QStringLiteral("ScaleY"));
    addInRow(*scale, {section.labels[3], section.scaleX, section.labels[4], section.scaleY});
    grid.addWidget(scale, 2, 3);

    // "Shine:" from 0 to 1 in percent.
    //: AppearanceCfg.lbl.shine
    section.labels[5] = labelOf(panel, tr("Shine:"));
    grid.addWidget(section.labels[5], 3, 0);
    grid.addWidget(
        sliderRow(panel, number(AppearanceEditing::shineSource(side), relative, zeroToOne),
                  QStringLiteral("Shine"), SliderMapping::linear(0.0, 1.0), section.shine,
                  section.shineUnit, section.shineSlider),
        3, 1);

    // "Offset:" x and y.
    //: AppearanceCfg.lbl.texture.offset
    section.labels[6] = labelOf(panel, tr("Offset:"));
    grid.addWidget(section.labels[6], 3, 2);
    auto* offset      = makeChild<QWidget>(&panel);
    section.labels[7] = labelOf(*offset, QStringLiteral("x:"));
    section.offsetU =
        spinBoxOf(*offset, number(AppearanceEditing::offsetUSource(side), texture, {}),
                  QStringLiteral("OffsetU"));
    section.labels[8] = labelOf(*offset, QStringLiteral("y:"));
    section.offsetV =
        spinBoxOf(*offset, number(AppearanceEditing::offsetVSource(side), texture, {}),
                  QStringLiteral("OffsetV"));
    addInRow(*offset, {section.labels[7], section.offsetU, section.labels[8], section.offsetV});
    grid.addWidget(offset, 3, 3);

    // "Opacity:" from 0 to 1 in percent.
    //: AppearanceCfg.lbl.opacity
    section.labels[9] = labelOf(panel, tr("Opacity:"));
    grid.addWidget(section.labels[9], 4, 0);
    grid.addWidget(
        sliderRow(panel, number(AppearanceEditing::opacitySource(side), relative, zeroToOne),
                  QStringLiteral("Opacity"), SliderMapping::linear(0.0, 1.0), section.opacity,
                  section.opacityUnit, section.opacitySlider),
        4, 1);

    // "Rotation:" in degrees, the slider from -pi to pi.
    //: AppearanceCfg.lbl.texture.rotation
    section.labels[10] = labelOf(panel, tr("Rotation:"));
    grid.addWidget(section.labels[10], 4, 2);
    grid.addWidget(
        sliderRow(
            panel,
            number(AppearanceEditing::rotationSource(side), unitGroup(UnitGroupId::ANGLE), {}),
            QStringLiteral("Rotation"), SliderMapping::linear(-std::numbers::pi, std::numbers::pi),
            section.rotation, section.rotationUnit, section.rotationSlider),
        4, 3);

    // "Opacity affects texture" and "Repeat:".
    section.opacityAffects = makeChild<BoolCheckBox>(
        &panel,
        m_scope->make<BoolBinding>(m_editingSelection,
                                   AppearanceEditing::opacityAffectsTextureSource(side)),
        //: AppearanceCfg.checkbox.opacityAffectsTexture
        tr("Opacity affects texture"));
    section.opacityAffects->setObjectName(QStringLiteral("OpacityAffectsTexture"));
    //: AppearanceCfg.checkbox.ttip.opacityAffectsTexture
    section.opacityAffects->setToolTip(
        tr("When enabled, component opacity also makes textured "
           "pixels transparent. When disabled, textured pixels "
           "keep their own opacity."));
    grid.addWidget(section.opacityAffects, 5, 0, 1, 2);
    //: AppearanceCfg.lbl.texture.repeat
    section.labels[11] = labelOf(panel, tr("Repeat:"));
    grid.addWidget(section.labels[11], 5, 2);
    section.edgeMode = makeChild<EnumComboBox>(
        &panel, m_scope->make<EnumBinding<Decal::EdgeMode>>(
                    m_editingSelection, AppearanceEditing::edgeModeSource(side),
                    std::span<const Decal::EdgeMode>(Decal::kAllEdgeModes)));
    section.edgeMode->setObjectName(QStringLiteral("EdgeMode"));
    grid.addWidget(section.edgeMode, 5, 3, Qt::AlignLeft);
}

std::shared_ptr<DoubleBinding> AppearancePanel::number(DoubleSource source, const UnitGroup& units,
                                                       const DoubleBinding::Options& options)
{
    return m_scope->make<DoubleBinding>(m_editingSelection, std::move(source), units, options);
}

QWidget* AppearancePanel::sliderRow(QWidget& parent, const std::shared_ptr<DoubleBinding>& binding,
                                    const QString& property, const SliderMapping& mapping,
                                    UnitSpinBox*& spin, UnitSelector*& unit, ValueSlider*& slider)
{
    auto* cell = makeChild<QWidget>(&parent);
    spin       = spinBoxOf(*cell, binding, property);
    unit       = makeChild<UnitSelector>(cell, binding);
    unit->setObjectName(property);
    slider = makeChild<ValueSlider>(cell, binding, mapping);
    slider->setObjectName(property);
    addInRow(*cell, {spin, unit, slider});
    return cell;
}

void AppearancePanel::connectSection(Side side, Section& section)
{
    BoolCheckBox& useDefault = *section.useDefault;
    // Disabled while the section uses the default (Java: mDefault.addEnableComponent(.., false));
    // the bound fields follow their sources' isEnabled.
    for (QWidget* const follower : std::array<QWidget*, 4>{section.texture, section.selectFile,
                                                           section.paint, section.paintHex})
    {
        useDefault.addEnableFollower(*follower, false);
    }

    // Select file and Delete (DecalFileActions).
    connect(section.selectFile, &QPushButton::clicked, this,
            guarded([this, side] { selectFile(side); }, QStringLiteral("chooseTextureBtn")));
    connect(section.deleteTexture, &QPushButton::clicked, this,
            guarded([this, side] { deleteTexture(side); }, QStringLiteral("deleteTextureBtn")));
    // Delete (Java's refreshDeleteButtonState on the combo box's action events), then at once and
    // on every change of the box enabled while the section does not use the default (its
    // follower, told after the combo box's model: makeSection()).
    const TextureComboBox* const texture       = section.texture;
    QPushButton* const           remove        = section.deleteTexture;
    const auto                   refreshDelete = [texture, remove] {
        remove->setEnabled(texture->decalModel().activeDecal() != nullptr);
    };
    connect(texture, &QComboBox::currentIndexChanged, this,
            guarded(refreshDelete, QStringLiteral("textureDropDown")));
    connect(texture, &QComboBox::activated, this,
            guarded(refreshDelete, QStringLiteral("textureDropDown")));
    refreshDelete();
    useDefault.addEnableFollower(*remove, false);

    // Edit: an image and not the default (Java: the builder's and the box's listeners); its action
    // is Java's editButtonAction() (editDecal()).
    connect(section.edit, &QPushButton::clicked, this,
            guarded([this, side] { editDecal(side); }, QStringLiteral("editBtn")));
    // Create texture: for the kinds Java supports, while not the default; its action is Java's
    // handleCreateTexture() (createTexture()).
    connect(section.createTexture, &QPushButton::clicked, this,
            guarded([this, side] { createTexture(side); }, QStringLiteral("createTextureBtn")));
    if (isTextureCreationSupported(m_mainKind))
    {
        //: AppearanceCfg.but.createTexture
        section.createTexture->setToolTip(tr("Create texture"));
        useDefault.addEnableFollower(*section.createTexture, false);
    }
    else
    {
        //: AppearanceCfg.but.createTexture.ttip.unsupported
        section.createTexture->setToolTip(
            tr("Automatic texture creation is not supported for this component type"));
        section.createTexture->setEnabled(false);
    }
    m_scope->keepConnection(
        m_editingSelection->addListener([this, side](BindingContext::Phase phase) {
            if (phase != BindingContext::Phase::READ)
            {
                refreshEditButton(side);
            }
        }));
    refreshEditButton(side);
}

void AppearancePanel::orderSectionFocus(const Section& section)
{
    // Java's order list of a section (AppearancePanel.java:641-858).
    const std::array<QWidget*, 17> order{
        section.useDefault,    section.texture,       section.selectFile,     section.edit,
        section.createTexture, section.deleteTexture, section.paint,          section.paintHex,
        section.shine,         section.opacity,       section.opacityAffects, section.scaleX,
        section.scaleY,        section.offsetU,       section.offsetV,        section.rotation,
        section.edgeMode};
    for (std::size_t i = 1; i < order.size(); ++i)
    {
        QWidget::setTabOrder(order.at(i - 1), order.at(i));
    }
}

void AppearancePanel::refreshEditButton(Side side)
{
    QPushButton* const edit = sectionOf(side).edit;
    if (edit == nullptr)
    {
        return;
    }
    edit->setEnabled(m_editing->isValid() && m_editingSelection->isValid() &&
                     !m_editing->usesDefault(side) &&
                     m_editing->builder(side).getImage().has_value());
}

// ----------------------------------------------------------------------------- the actions

void AppearancePanel::selectFile(Side side)
{
    // The question runs the event loop, in which the dialog may go with this panel: the actions
    // get services of their own (a copy) and check the model themselves.
    const GuiServices services = m_services;
    DecalListModel&   model    = sectionOf(side).texture->decalModel();
    static_cast<void>(DecalFileActions::selectFile(this, services, model));
}

void AppearancePanel::editDecal(Side side)
{
    // AppearancePanel.editButtonAction(): EditDecalHelper.editDecal() of the main component and
    // the builder's image, then builder.setImage() of the image it gives (which reaches every
    // selected component). The questions run the event loop, in which the dialog may go with this
    // panel: the editor gets services and requests of its own (copies), and the model is checked
    // again before its image is set.
    if (!m_editing->isValid())
    {
        return;
    }
    const std::optional<std::string>& name = m_editing->builder(side).getImage();
    if (!name.has_value())
    {
        return;
    }
    std::shared_ptr<DecalImage> image = m_document->findDecalImage(*name);
    if (image == nullptr)
    {
        return;
    }
    const GuiServices          services    = m_services;
    OpenRocketDocument&        document    = *m_document;
    Preferences&               preferences = services.preferences();
    const DecalEditor::Request request{
        .componentId = m_editing->mainId(),
        .image       = std::move(image),
        .inside      = side == Side::INSIDE,
        .preference  = DecalEditorPreferences::editor(preferences),
        .rememberEditor =
            [&preferences](const DecalEditor::Editor& editor) {
                DecalEditorPreferences::setEditor(preferences, editor);
            },
        // The orchestrator's decision O-M5-21: the copy of "just this one" is one more image.
        .copyRefusal =
            [&document] {
                return ComponentLimits::refusal(document, {.decalImages = 1}, DecalEditor::title());
            }};
    const QPointer<AppearancePanel>   alive(this);
    const std::shared_ptr<DecalImage> edited = DecalEditor::edit(this, services, document, request);
    if (edited == nullptr || alive.isNull() || !m_editing->isValid())
    {
        return;
    }
    m_editing->setImage(side, edited->getName());
}

void AppearancePanel::createTexture(Side side)
{
    // AppearancePanel.handleCreateTexture(): the texture made, registered and chosen on the section
    // (DecalFileActions::createTexture()), the transforms reset when asked, then the decal editor
    // (editButtonAction()). The questions run the event loop, in which the dialog may go with this
    // panel: the actions get services and the component's id of their own (copies), and the panel
    // and the model are checked again afterwards.
    if (!m_editing->isValid())
    {
        return;
    }
    const GuiServices                                     services = m_services;
    const Uuid                                            mainId   = m_editing->mainId();
    const QPointer<AppearancePanel>                       alive(this);
    const std::optional<DecalFileActions::CreatedTexture> created = DecalFileActions::createTexture(
        this, services, sectionOf(side).texture->decalModel(), mainId);
    if (!created.has_value() || alive.isNull() || !m_editing->isValid())
    {
        return;
    }
    if (created->resetTransforms)
    {
        m_editing->resetTextureTransforms(side);
    }
    editDecal(side);
}

void AppearancePanel::deleteTexture(Side side)
{
    const GuiServices               services = m_services;
    const QPointer<TextureComboBox> texture(sectionOf(side).texture);
    const QPointer<QPushButton>     remove(sectionOf(side).deleteTexture);
    const bool removed = DecalFileActions::deleteTexture(this, services.prompts(),
                                                         sectionOf(side).texture->decalModel());
    // Java's onUpdateState after a removal: Delete as the selection is now ("<none>"). The
    // question ran the event loop, in which the tab may have gone.
    const TextureComboBox* const combo  = texture.data();
    QPushButton* const           button = remove.data();
    if (removed && combo != nullptr && button != nullptr)
    {
        button->setEnabled(combo->decalModel().activeDecal() != nullptr);
    }
}

// ------------------------------------------------------------------------------- lifetime

bool AppearancePanel::commitAll()
{
    bool taken = m_figureHex != nullptr && m_figureHex->commit();
    for (const Section& section : m_sections)
    {
        if (section.paintHex != nullptr)
        {
            taken = section.paintHex->commit() || taken;
        }
    }
    return taken;
}

void AppearancePanel::release() noexcept
{
    if (m_editing != nullptr)
    {
        m_editing->release();
    }
}

bool AppearancePanel::isTextureCreationSupported(ComponentKind kind) noexcept
{
    // TextureCreationService.isComponentSupported().
    return TextureCreationService::isComponentSupported(kind);
}

}  // namespace QtRocket::Gui

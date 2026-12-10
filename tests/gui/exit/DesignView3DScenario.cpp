#include "exit/DesignView3DScenario.h"

#include <array>
#include <cstddef>
#include <filesystem>
#include <format>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QAbstractButton>
#include <QAction>
#include <QCheckBox>
#include <QColor>
#include <QComboBox>
#include <QEvent>
#include <QPoint>
#include <QPointer>
#include <QPushButton>
#include <QSize>
#include <QString>
#include <QTest>
#include <QToolButton>
#include <QVariant>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>

#include "HeadlessView3DBackend.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/View3DPreferences.h"
#include "QtRocket/gui/app/ApplicationContext.h"
#include "QtRocket/gui/app/ApplicationSession.h"
#include "QtRocket/gui/binding/ComponentSelection.h"
#include "QtRocket/gui/configdialog/ComponentConfigDialog.h"
#include "QtRocket/gui/configdialog/RocketComponentConfig.h"
#include "QtRocket/gui/dialogs/DisplaySettingsDialog.h"
#include "QtRocket/gui/dialogs/GraphicsPreferencesPanel.h"
#include "QtRocket/gui/dialogs/PreferencesDialog.h"
#include "QtRocket/gui/figure/DesignViewColors.h"
#include "QtRocket/gui/figure/RocketPanel.h"
#include "QtRocket/gui/figure/ScaleSelector.h"
#include "QtRocket/gui/figure/ViewRotationControl.h"
#include "QtRocket/gui/figure3d/View3D.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/WindowManager.h"
#include "QtRocket/gui/settings/GuiPreferenceKeys.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/PreferencesTab.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/View3DBackend.h"
#include "QtRocket/gui/util/View3DSurface.h"
#include "QtRocket/gui/widgets/ColorChooserButton.h"
#include "QtRocket/gui/widgets/NumberSpinBox.h"
#include "QtRocket/gui/widgets/ThemedToggleButton.h"
#include "QtRocket/preferences/PreferenceKeys.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Strings.h"
#include "dialogs/PreferencesPageTranscript.h"
#include "exit/DesignTabScenario.h"
#include "exit/OpenDesignWindows.h"
#include "exit/ScenarioInput.h"
#include "figure/FigureMouse.h"
#include "figure/RocketPanel3DTestSupport.h"
#include "figure3d/Figure3DScenePinChecks.h"
#include "figure3d/Figure3DSceneSupport.h"
#include "figure3d/View3DMouse.h"
#include "goldens/GoldenGuiReference.h"

namespace QtRocket::Gui::Test
{

namespace
{

using QtRocket::Test::GuiClick3D;
using QtRocket::Test::GuiComponentPath;
using QtRocket::Test::GuiDesignViewCamera;
using QtRocket::Test::GuiDesignViewRibbon;
using QtRocket::Test::GuiDesignViewState;
using QtRocket::Test::GuiDisplay3DState;
using QtRocket::Test::GuiDisplayEdit;
using QtRocket::Test::GuiDisplayEditKind;
using QtRocket::Test::GuiDisplaySettingsState;
using QtRocket::Test::GuiGraphicsEdit;
using QtRocket::Test::GuiGraphicsPageState;
using QtRocket::Test::GuiQuestion;
using QtRocket::Test::GuiQuestionKind;
using QtRocket::Test::GuiScenarioStep;
using QtRocket::Test::GuiStepKind;
using QtRocket::Test::GuiStepRecord;
using QtRocket::Test::kGuiDesignView3DApplicationKeys;
using QtRocket::Test::kGuiDisplay3DCheckBoxes;
using QtRocket::Test::kGuiGraphicsBoxes;
using QtRocket::Test::kGuiRenderQualities;
using QtRocket::Test::kGuiViewSeparator;
using ScenarioInput::activateWindowOf;
using ScenarioInput::bringIntoView;
using ScenarioInput::chooseComboItem;
using ScenarioInput::click;
using ScenarioInput::setChecked;
using ScenarioInput::settle;
using ScenarioInput::settleAndDelete;
using ScenarioInput::shortClassName;
using ScenarioInput::showTab;
using ScenarioInput::triggerAction;
using ScenarioInput::typeNumber;
using Item = DesignViewColors::Item;

/// @p text as UTF-8.
[[nodiscard]] std::string utf8(const QString& text)
{
    return QtStrings::toUtf8(text);
}

/// @p color as the records write a colour: [r, g, b, a].
[[nodiscard]] std::vector<int> rgba(const QColor& color)
{
    return {color.red(), color.green(), color.blue(), color.alpha()};
}

/// A getter of an application's 3D flag (View3DPreferences', View3DBackend's).
using FlagGetter = bool (*)(const Preferences&);

/// The application's 3D flags a record holds (kGuiDesignView3DApplicationKeys but the level of
/// detail, the drag sensitivity and the default colours) with their getters.
const std::array<std::pair<std::string_view, FlagGetter>, 12> kApplicationFlags{
    std::pair{PreferenceKeys::kOpenglEnabled, &View3DBackend::enabledInPreferences},
    std::pair{PreferenceKeys::kOpenglEnableAa, &View3DPreferences::isAntiAliasingEnabled},
    std::pair{PreferenceKeys::kOpenglEnableMsaa, &View3DPreferences::isMsaaEnabled},
    std::pair{PreferenceKeys::kOpenglEnableShadows, &View3DPreferences::isShadowsEnabled},
    std::pair{PreferenceKeys::kOpenglEnableAmbientOcclusion,
              &View3DPreferences::isAmbientOcclusionEnabled},
    std::pair{PreferenceKeys::kOpenglReduceEffectsDuringInteraction,
              &View3DPreferences::shouldReduceEffectsDuringInteraction},
    std::pair{PreferenceKeys::kOpenglEnableRoughnessBump,
              &View3DPreferences::isRoughnessBumpEnabled},
    std::pair{PreferenceKeys::kOpenglShowOriginAxes, &View3DPreferences::isOriginAxesVisible},
    std::pair{PreferenceKeys::kOpenglShowLightVisualizers,
              &View3DPreferences::areLightVisualizersVisible},
    std::pair{PreferenceKeys::kOpenglShowCameraPointOfInterest,
              &View3DPreferences::isCameraPointOfInterestVisible},
    std::pair{PreferenceKeys::kOpenglRotateRocketOnDrag, &View3DPreferences::isRotateRocketOnDrag},
    std::pair{PreferenceKeys::kOpenglScaleCaretsWithView, &View3DPreferences::isCaretScaleWithView},
};

/// The name of @p quality, its RenderQuality constant's, as the records write a level of detail
/// (kGuiRenderQualities: RenderQuality's constants in their order).
[[nodiscard]] std::string renderQualityName(RenderQuality quality)
{
    const auto index = static_cast<std::size_t>(quality);
    return index < kGuiRenderQualities.size() ? std::string(kGuiRenderQualities.at(index))
                                              : std::format("quality {}", index);
}

/// The level of detail of the item @p index of the combo box @p combo (its item's data, the
/// RenderQuality's ordinal: GraphicsPreferencesPanel's and DisplaySettingsDialog's combo boxes),
/// by its name; "" for no item.
[[nodiscard]] std::string qualityItemName(const QComboBox& combo, int index)
{
    if (index < 0 || index >= combo.count())
    {
        return {};
    }
    return renderQualityName(static_cast<RenderQuality>(combo.itemData(index).toInt()));
}

/// The item of @p combo whose level of detail is named @p name; nullopt for none.
[[nodiscard]] std::optional<int> qualityItemIndex(const QComboBox& combo, std::string_view name)
{
    for (int index = 0; index < combo.count(); ++index)
    {
        if (qualityItemName(combo, index) == name)
        {
            return index;
        }
    }
    return std::nullopt;
}

/// Whether the item @p index of @p combo is Qt's separator item (QComboBox::insertSeparator(): its
/// accessible description "separator").
[[nodiscard]] bool isSeparatorItem(const QComboBox& combo, int index)
{
    return combo.itemData(index, Qt::AccessibleDescriptionRole).toString() ==
           QStringLiteral("separator");
}

/// The item of @p combo whose text is @p text, never the separator; nullopt for none.
[[nodiscard]] std::optional<int> textItemIndex(const QComboBox& combo, std::string_view text)
{
    for (int index = 0; index < combo.count(); ++index)
    {
        if (!isSeparatorItem(combo, index) && utf8(combo.itemText(index)) == text)
        {
            return index;
        }
    }
    return std::nullopt;
}

/// The design view of @p window (every design window has one).
[[nodiscard]] RocketPanel& rocketPanelOf(const MainWindow& window)
{
    RocketPanel* const panel = window.componentRocketPanel();
    QTROCKET_ASSERT(panel != nullptr);
    return *panel;
}

/// The design view's ribbon of @p panel as the records hold it.
[[nodiscard]] GuiDesignViewRibbon ribbonOf(const RocketPanel& panel)
{
    const QToolButton&        pan      = panel.panViewButton();
    const ThemedToggleButton& calipers = panel.showCalipersButton();
    const QComboBox* const    zoom     = panel.scaleSelector().scaleCombo();
    return {.panEnabled       = pan.isEnabled(),
            .panSelected      = pan.isChecked(),
            .rotationEnabled  = panel.rotationControl().isEnabled(),
            .calipersVisible  = calipers.isVisible(),
            .calipersEnabled  = calipers.isEnabled(),
            .calipersSelected = calipers.isChecked(),
            .zoom             = zoom != nullptr ? utf8(zoom->currentText()) : std::string()};
}

/// The 3D view @p panel shows, live: its 3D view, with a surface; null otherwise.
[[nodiscard]] View3D* shownLive3DView(const RocketPanel& panel)
{
    View3D* const view = panel.view3D();
    return panel.is3D() && view != nullptr && view->isLive() && view->surface() != nullptr
               ? view
               : nullptr;
}

/// The 3D view's size of @p panel as the records hold it: its surface's while a live 3D view
/// shows, else the figure holder's contents (where the 3D view shows).
[[nodiscard]] std::array<int, 2> canvasOf(const RocketPanel& panel)
{
    if (const View3D* const view = shownLive3DView(panel); view != nullptr)
    {
        const QSize size = view->surface()->widget().size();
        return {size.width(), size.height()};
    }
    const QSize size = figureSizeOf(panel);
    return {size.width(), size.height()};
}

/// Whether the record of @p step holds the camera (the tool's DesignView3D: after a 3D view chosen,
/// a zoom level, Zoom to fit and F).
[[nodiscard]] bool recordsCamera(const GuiScenarioStep& step)
{
    switch (step.kind)
    {
        case GuiStepKind::SELECT_VIEW:
            return QtRocket::Test::isGuiView3D(step.item);
        case GuiStepKind::ZOOM_LEVEL:
        case GuiStepKind::ZOOM_TO_FIT:
            return true;
        case GuiStepKind::KEY:
            return step.key == "F";
        default:
            return false;
    }
}

/// The keys of a click's "with": "" none, "shift" Shift, "ctrl" Ctrl (the Command key on macOS);
/// nullopt for another.
[[nodiscard]] std::optional<Qt::KeyboardModifiers> modifiersOf(std::string_view with)
{
    if (with.empty())
    {
        return Qt::KeyboardModifiers{};
    }
    if (with == "shift")
    {
        return Qt::KeyboardModifiers{Qt::ShiftModifier};
    }
    if (with == "ctrl")
    {
        return Qt::KeyboardModifiers{Qt::ControlModifier};
    }
    return std::nullopt;
}

/// The colour row of View settings whose colour button or reset button is @p field (the 3D rows'
/// of version 5); nullopt for another field.
[[nodiscard]] std::optional<Item> threeDColorItem(std::string_view field)
{
    if (field == "color3DButton" || field == "reset3DBgButton")
    {
        return Item::BACKGROUND_3D;
    }
    if (field == "textColor3DButton" || field == "reset3DTextButton")
    {
        return Item::TEXT_3D;
    }
    return std::nullopt;
}

/// The check box of View settings named @p field (kGuiDisplay3DCheckBoxes, in the order of
/// DisplaySettingsDialog::kChecks); nullopt for another field.
[[nodiscard]] std::optional<DisplaySettingsDialog::Check> threeDCheck(std::string_view field)
{
    static_assert(kGuiDisplay3DCheckBoxes.size() == DisplaySettingsDialog::kChecks.size());
    for (std::size_t index = 0; index < kGuiDisplay3DCheckBoxes.size(); ++index)
    {
        if (kGuiDisplay3DCheckBoxes.at(index) == field)
        {
            return DisplaySettingsDialog::kChecks.at(index);
        }
    }
    return std::nullopt;
}

/// The check box of the Graphics page @p page whose object name is @p name (the page's local
/// variable); null for none.
[[nodiscard]] QCheckBox* graphicsBox(const GraphicsPreferencesPanel& page, std::string_view name)
{
    return page.findChild<QCheckBox*>(QtStrings::fromUtf8(name));
}

/// Why a user cannot use @p widget, named @p name: it is not shown, or disabled; "" when a user
/// can.
[[nodiscard]] std::string unusable(const QWidget& widget, std::string_view name)
{
    if (!widget.isVisible())
    {
        return std::format("the field {} is not shown", name);
    }
    return widget.isEnabled() ? std::string() : std::format("the field {} is disabled", name);
}

/// The enabled state of a group of View settings' 3D controls in @p dialog, which a record holds
/// once per group (GuiDisplay3DState::renderingEnabled, advancedEnabled): @p enabled is the first
/// control's (the level of detail's combo box, the origin axes' check box), and each check box of
/// @p checks must have the same, as OpenRocket enables each group together
/// (DisplaySettingsDialog.setRenderingControlsEnabled(), setAdvancedControlsEnabled(); the tool
/// fails its run otherwise): a check box with another state fails the test, which the record alone
/// would not show.
[[nodiscard]] bool groupEnabled(const DisplaySettingsDialog& dialog, std::string_view group,
                                bool enabled, std::span<const DisplaySettingsDialog::Check> checks)
{
    for (const DisplaySettingsDialog::Check check : checks)
    {
        const QCheckBox& box = dialog.checkBox(check);
        if (box.isEnabled() != enabled)
        {
            ADD_FAILURE() << std::format(
                "View settings' {} has {} {} where its first control is {}", group,
                utf8(box.objectName()), enabled ? "disabled" : "enabled",
                enabled ? "enabled" : "disabled");
        }
    }
    return enabled;
}

}  // namespace

// ================================================================================ the scenario

DesignView3DScenario::DesignView3DScenario(const std::filesystem::path& directory, QSize canvas)
  : DesignTabScenario(directory),
    m_backend(session().context().services().preferences()),
    m_services(session().context().services()),
    m_canvas(canvas)
{
    m_services.setView3DBackend(&m_backend);
    m_windows = std::make_unique<OpenDesignWindows>(m_services);
}

DesignView3DScenario::~DesignView3DScenario()
{
    // The scenario's windows go before the application's services they share.
    m_windows = nullptr;
}

GuiStepRecord DesignView3DScenario::record(const GuiScenarioStep& step) const
{
    GuiStepRecord           record = DesignTabScenario::record(step);
    const MainWindow* const shown  = window();
    if (shown == nullptr)
    {
        return record;
    }
    if (QtRocket::Test::isGuiViewStep(step.kind))
    {
        record.questions = stepQuestions();
        record.clipboardText.reset();
    }
    record.designView                    = designViewState(*shown, step, m_services.preferences());
    record.designView->doubleClickWindow = m_doubleClickWindow;
    record.designView->doubleClickComponent = m_doubleClickComponent;
    record.designView->newWindowViews       = m_newWindowViews;
    return record;
}

GuiDesignViewState DesignView3DScenario::designViewState(const MainWindow&      window,
                                                         const GuiScenarioStep& step,
                                                         const Preferences&     preferences)
{
    const RocketPanel& panel = rocketPanelOf(window);
    GuiDesignViewState state;
    state.view   = utf8(panel.viewSelector().currentText());
    state.views  = viewItems(panel.viewSelector());
    state.ribbon = ribbonOf(panel);
    state.canvas = canvasOf(panel);
    if (recordsCamera(step))
    {
        state.camera = designViewCamera(panel);
    }
    state.documentPreferences = QtRocket::Test::guiDesignViewDocumentPreferences(
        window.document().getDocumentPreferences());
    state.applicationPreferences = applicationPreferences(preferences);
    return state;
}

std::vector<std::string> DesignView3DScenario::viewItems(const QComboBox& combo)
{
    std::vector<std::string> items;
    items.reserve(static_cast<std::size_t>(combo.count()));
    for (int index = 0; index < combo.count(); ++index)
    {
        items.push_back(isSeparatorItem(combo, index) ? std::string(kGuiViewSeparator)
                                                      : utf8(combo.itemText(index)));
    }
    return items;
}

std::optional<GuiDesignViewCamera> DesignView3DScenario::designViewCamera(const RocketPanel& panel)
{
    const View3D* const view = panel.view3D();
    if (view == nullptr || view->orchestrator() == nullptr)
    {
        return std::nullopt;
    }
    const QtRocket::Test::SceneCameraValues values =
        QtRocket::Test::sceneCameraValuesOf(*view->orchestrator());
    return GuiDesignViewCamera{
        .viewport  = values.viewport,
        .angleX    = static_cast<double>(values.angleX),
        .angleY    = static_cast<double>(values.angleY),
        .distance  = static_cast<double>(values.distance),
        .fov       = static_cast<double>(values.fov),
        .lookAt    = {static_cast<double>(values.lookAt[0]), static_cast<double>(values.lookAt[1]),
                      static_cast<double>(values.lookAt[2])},
        .zoomScale = static_cast<double>(values.zoomScale),
        .fitting   = values.fitting};
}

std::map<std::string, std::string, std::less<>> DesignView3DScenario::applicationPreferences(
    const Preferences& preferences)
{
    std::map<std::string, std::string, std::less<>> values;
    for (const auto& [key, getter] : kApplicationFlags)
    {
        values.emplace(std::string(key), getter(preferences) ? "true" : "false");
    }
    values.emplace(std::string(PreferenceKeys::kOpenglRenderQuality),
                   renderQualityName(View3DPreferences::getDefaultRenderQuality(preferences)));
    values.emplace(
        std::string(PreferenceKeys::kOpenglDragRotationSensitivity),
        QtRocket::Test::guiFloatText(View3DPreferences::getDragRotationSensitivity(preferences)));
    for (const std::string_view key :
         {GuiPreferenceKeys::kDefault3dBackgroundColor, GuiPreferenceKeys::kDefault3dTextColor})
    {
        if (const std::optional<std::string> stored = preferences.get(key); stored.has_value())
        {
            values.emplace(std::string(key), *stored);
        }
    }
    QTROCKET_ASSERT(values.size() <= kGuiDesignView3DApplicationKeys.size());
    return values;
}

GuiGraphicsPageState DesignView3DScenario::graphicsPageState(const GraphicsPreferencesPanel& page)
{
    GuiGraphicsPageState state;
    for (const std::string_view name : kGuiGraphicsBoxes)
    {
        if (const QCheckBox* const box = graphicsBox(page, name); box != nullptr)
        {
            state.boxes.emplace(std::string(name),
                                QtRocket::Test::GuiCheckBoxState{.checked = box->isChecked(),
                                                                 .enabled = box->isEnabled()});
        }
    }
    const QComboBox& quality         = page.renderQualityCombo();
    state.quality                    = qualityItemName(quality, quality.currentIndex());
    state.qualityEnabled             = quality.isEnabled();
    const NumberSpinBox& sensitivity = page.dragSensitivitySpinner();
    state.sensitivity                = Strings::javaDoubleToString(sensitivity.value());
    state.sensitivityEnabled         = sensitivity.isEnabled();
    return state;
}

std::string DesignView3DScenario::perform(const GuiScenarioStep& step)
{
    m_doubleClickWindow.reset();
    m_doubleClickComponent.reset();
    m_newWindowViews.reset();
    if (step.kind != GuiStepKind::OPEN && !QtRocket::Test::isGuiViewStep(step.kind))
    {
        return DesignTabScenario::perform(step);
    }
    beginStep(step);
    if (step.kind == GuiStepKind::OPEN)
    {
        return open(step);
    }
    if (window() == nullptr)
    {
        return "the scenario's window is not open";
    }
    switch (step.kind)
    {
        case GuiStepKind::SELECT_VIEW:
            return selectView(step);
        case GuiStepKind::CLICK_3D:
            return click3D(step);
        case GuiStepKind::ZOOM_LEVEL:
            return zoomLevel(step);
        case GuiStepKind::ZOOM_TO_FIT:
            return zoomToFit();
        case GuiStepKind::PAN_VIEW:
            return panView(step);
        case GuiStepKind::KEY:
            return key(step);
        case GuiStepKind::GRAPHICS:
            return graphics(step);
        case GuiStepKind::NEW_WINDOW:
            return newWindow();
        default:
            QTROCKET_UNREACHABLE();
    }
}

// =================================================================================== the steps

std::string DesignView3DScenario::open(const GuiScenarioStep& step)
{
    if (window() != nullptr)
    {
        return "the scenario's window is open already";
    }
    const WindowManager& start = session().windows();
    if (start.windowCount() != 1)
    {
        return std::format("{} windows are open at the start, not one", start.windowCount());
    }
    const Result<std::filesystem::path> file = QtRocket::Test::guiRepositoryFile(step.file);
    if (!file)
    {
        return file.error().message;
    }
    MainWindow* const opened = m_windows->openThroughFileOpen(*file, prompts());
    if (opened == nullptr)
    {
        return "File > Open of a New design's window opened no window of the design";
    }
    setScenarioWindow(opened);
    // The design's window is the only one, as OpenRocket's File > Open replaced its start's.
    const MainWindow* const first = start.windows().front();
    QTROCKET_ASSERT(first != nullptr);
    if (std::string problem = triggerAction(first->menus().closeAction(),
                                            "File > Close design of the start's window");
        !problem.empty())
    {
        return problem;
    }
    settleAndDelete();
    if (start.windowCount() != 0)
    {
        return "the start's window stays open after File > Close design";
    }
    if (m_canvas.isValid() && !sizeFigureHolder(*opened, rocketPanelOf(*opened), m_canvas))
    {
        const QSize size = figureSizeOf(rocketPanelOf(*opened));
        return std::format("the figure holder is {} x {}, not {} x {}", size.width(), size.height(),
                           m_canvas.width(), m_canvas.height());
    }
    return {};
}

RocketPanel& DesignView3DScenario::designView() const
{
    return rocketPanelOf(scenarioWindow());
}

View3D* DesignView3DScenario::live3DView(std::string& problem) const
{
    View3D* const view = shownLive3DView(designView());
    if (view == nullptr)
    {
        problem = "the design view shows no live 3D view";
    }
    return view;
}

std::string DesignView3DScenario::selectView(const GuiScenarioStep& step)
{
    const RocketPanel&       panel = designView();
    QComboBox&               combo = panel.viewSelector();
    const std::optional<int> index = textItemIndex(combo, step.item);
    if (!index.has_value())
    {
        return std::format("the view combo box has no item {}", step.item);
    }
    if (combo.currentIndex() == *index)
    {
        return std::format("the view combo box shows {} already", step.item);
    }
    if (std::string problem = bringIntoView(combo); !problem.empty())
    {
        return problem;
    }
    if (std::string problem = chooseComboItem(combo, *index, "viewSelector"); !problem.empty())
    {
        return problem;
    }
    settle();
    if (!QtRocket::Test::isGuiView3D(step.item))
    {
        return panel.is3D() ? std::string("the design view still shows a 3D view") : std::string();
    }
    std::string problem;
    static_cast<void>(live3DView(problem));
    return problem;
}

std::string DesignView3DScenario::click3D(const GuiScenarioStep& step)
{
    if (!step.click3D.has_value())
    {
        return "the step has no click";
    }
    const GuiClick3D&                          click     = *step.click3D;
    const std::optional<Qt::KeyboardModifiers> modifiers = modifiersOf(click.with);
    if (!modifiers.has_value())
    {
        return std::format("a click is made with shift or ctrl, not {}", click.with);
    }
    if (click.doubleClick && (!click.path.has_value() || !click.with.empty()))
    {
        return "a double click is made on a component without a key held";
    }
    if (click.doubleClick != (click.dialogButton == "ok"))
    {
        return "a double click's configuration dialog is closed with ok, and only a double "
               "click's";
    }
    std::string         problem;
    const View3D* const view = live3DView(problem);
    if (view == nullptr)
    {
        return problem;
    }
    std::optional<QPoint> point;
    if (!click.path.has_value())
    {
        if (!click.with.empty())
        {
            return "a click on nothing holds no key (OpenRocket's Shift+click on nothing stays "
                   "pending, its Ctrl+click on nothing clears the selection)";
        }
        point = emptyScenePointOf(*view);
        if (!point.has_value())
        {
            return "every corner of the 3D view picks something";
        }
    }
    else
    {
        const Result<const RocketComponent*> component = QtRocket::Test::resolveGuiComponentPath(
            scenarioWindow().document().getRocket(), *click.path);
        if (!component)
        {
            return component.error().message;
        }
        point = scenePointOf(*view, (*component)->getId());
        if (!point.has_value())
        {
            return std::format("no point of the 3D view picks {}",
                               QtRocket::Test::guiComponentPathText(*click.path));
        }
    }
    QWidget& surface = view->surface()->widget();
    clickAt(surface, *point, Qt::LeftButton, *modifiers);
    if (click.doubleClick)
    {
        secondClickAt(surface, *point, Qt::LeftButton, *modifiers);
    }
    settle();
    return click.doubleClick ? closeDoubleClickDialog(click.dialogButton) : std::string();
}

std::string DesignView3DScenario::closeDoubleClickDialog(const std::string& button)
{
    const ComponentConfigDialog* const dialog = ComponentConfigDialog::dialog();
    if (dialog == nullptr || !dialog->isVisible())
    {
        return "the double click opened no configuration dialog";
    }
    const RocketComponentConfig& panel = dialog->configurator();
    m_doubleClickWindow                = shortClassName(panel);
    if (const std::shared_ptr<ComponentSelection>& selection = panel.selection();
        selection != nullptr)
    {
        m_doubleClickComponent = QtRocket::Test::guiComponentPathOf(selection->getMain());
    }
    if (button != "ok")
    {
        return "the configuration dialog is closed with ok";
    }
    std::string problem = click(panel.okButton(), "OK");
    settleAndDelete();
    if (problem.empty() && ComponentConfigDialog::isDialogVisible())
    {
        problem = "the configuration dialog stays open after OK";
    }
    return problem;
}

std::string DesignView3DScenario::zoomLevel(const GuiScenarioStep& step)
{
    std::string problem;
    if (live3DView(problem) == nullptr)
    {
        return problem;
    }
    QComboBox* const combo = designView().scaleSelector().scaleCombo();
    QTROCKET_ASSERT(combo != nullptr);
    const std::optional<int> index = textItemIndex(*combo, step.item);
    if (!index.has_value())
    {
        return std::format("the zoom selector has no level {}", step.item);
    }
    if (utf8(combo->currentText()) == step.item)
    {
        return std::format("the zoom selector shows {} already", step.item);
    }
    if (problem = unusable(*combo, "scaleSelectorCombo"); !problem.empty())
    {
        return problem;
    }
    if (!activateWindowOf(*combo))
    {
        return "the window of the zoom selector does not become active";
    }
    chooseItem(*combo, *index);
    settle();
    return utf8(combo->currentText()) == step.item
               ? std::string()
               : std::format("the zoom selector shows {} after {} was chosen",
                             utf8(combo->currentText()), step.item);
}

std::string DesignView3DScenario::zoomToFit()
{
    std::string problem;
    if (live3DView(problem) == nullptr)
    {
        return problem;
    }
    QToolButton* const button = designView().scaleSelector().zoomFitButton();
    QTROCKET_ASSERT(button != nullptr);
    problem = click(*button, "zoomFitButton");
    settle();
    return problem;
}

std::string DesignView3DScenario::panView(const GuiScenarioStep& step)
{
    std::string problem;
    if (live3DView(problem) == nullptr)
    {
        return problem;
    }
    QToolButton& button = designView().panViewButton();
    if (button.isChecked() == step.checked)
    {
        return std::format("the pan toggle is {} already", step.checked ? "on" : "off");
    }
    if (problem = click(button, "panViewButton"); !problem.empty())
    {
        return problem;
    }
    settle();
    return button.isChecked() == step.checked
               ? std::string()
               : std::format("the pan toggle stays {} after a click", step.checked ? "off" : "on");
}

std::string DesignView3DScenario::key(const GuiScenarioStep& step)
{
    std::string         problem;
    const View3D* const view = live3DView(problem);
    if (view == nullptr)
    {
        return problem;
    }
    QWidget& surface = view->surface()->widget();
    if (step.key == "F")
    {
        static_cast<void>(sendKey(surface, QEvent::KeyPress, Qt::Key_F));
        static_cast<void>(sendKey(surface, QEvent::KeyRelease, Qt::Key_F));
        settle();
        return {};
    }
    if (step.key == "Escape")
    {
        const RocketPanel& panel = designView();
        if (!panel.isPanViewModeActive())
        {
            return "Escape changes nothing: the pan mode is off";
        }
        if (!activateWindowOf(surface))
        {
            return "the window of the 3D view does not become active";
        }
        QTest::keyClick(&surface, Qt::Key_Escape);
        settle();
        return panel.isPanViewModeActive() ? std::string("the pan mode stays on after Escape")
                                           : std::string();
    }
    return std::format("no key {} of the 3D view", step.key);
}

std::string DesignView3DScenario::graphics(const GuiScenarioStep& step)
{
    if (!step.graphics.has_value())
    {
        return "the step has no answer to the Graphics page";
    }
    if (step.graphics->button != "ok")
    {
        return "the Preferences dialog is closed with ok (bug 123: OpenRocket's Cancel leaves the "
               "open 3D views with the discarded live settings)";
    }
    std::string problem =
        triggerAction(scenarioWindow().menus().preferencesAction(), "Edit > Preferences");
    if (!problem.empty())
    {
        return problem;
    }
    settle();
    // The dialog does not block (WindowManager::showPreferences()): it is driven here.
    PreferencesDialog* const dialog = m_windows->windows().preferencesDialog();
    if (dialog == nullptr || !dialog->isVisible())
    {
        return "Edit > Preferences shows no Preferences dialog";
    }
    const QPointer<PreferencesDialog> alive(dialog);
    problem = graphicsPage(*dialog, *step.graphics);
    if (problem.empty())
    {
        QPushButton* const ok = dialog->okButton();
        QTROCKET_ASSERT(ok != nullptr);
        problem = click(*ok, "OK");
        settleAndDelete();
    }
    if (PreferencesDialog* const open = alive.data(); open != nullptr && open->isVisible())
    {
        // A failure: the dialog is closed, so that the run goes on.
        problem =
            problem.empty() ? std::string("the Preferences dialog stays open after OK") : problem;
        open->reject();
        settleAndDelete();
    }
    return problem;
}

std::string DesignView3DScenario::graphicsPage(PreferencesDialog&                       dialog,
                                               const QtRocket::Test::GuiGraphicsAnswer& answer)
{
    const QPointer<PreferencesDialog> alive(&dialog);
    if (std::string problem = showTab(*dialog.tabs(), static_cast<int>(PreferencesTab::GRAPHICS));
        !problem.empty())
    {
        return problem;
    }
    GraphicsPreferencesPanel* const page = dialog.graphicsPage();
    if (page == nullptr || dialog.tabs()->currentWidget() != page)
    {
        return "the Preferences dialog shows no Graphics page";
    }
    GuiQuestion question;
    question.kind          = GuiQuestionKind::GRAPHICS;
    question.title         = utf8(dialog.windowTitle());
    question.graphicsShown = graphicsPageState(*page);
    const std::size_t at   = stepQuestions().size();
    stepQuestions().push_back(std::move(question));
    for (std::size_t index = 0; index < answer.edits.size(); ++index)
    {
        std::string problem = graphicsEdit(*page, answer.edits[index]);
        settle();
        if (!problem.empty())
        {
            return std::format("edit {} of the Graphics page: {}", index, problem);
        }
        if (alive.isNull())
        {
            return "the Preferences dialog went during the page's edits";
        }
    }
    stepQuestions()[at].graphicsAnswered = graphicsPageState(*page);
    return {};
}

std::string DesignView3DScenario::graphicsEdit(GraphicsPreferencesPanel& page,
                                               const GuiGraphicsEdit&    edit)
{
    if (QCheckBox* const box = graphicsBox(page, edit.field); box != nullptr)
    {
        return setChecked(*box, edit.checked, edit.field);
    }
    if (edit.field == "renderQualityCombo")
    {
        QComboBox&               combo = page.renderQualityCombo();
        const std::optional<int> index = qualityItemIndex(combo, edit.item);
        if (!index.has_value())
        {
            return std::format("the level of detail has no item {}", edit.item);
        }
        if (std::string problem = unusable(combo, edit.field); !problem.empty())
        {
            return problem;
        }
        return chooseComboItem(combo, *index, edit.field);
    }
    if (edit.field == "dragSensitivitySpinner")
    {
        NumberSpinBox& spinner = page.dragSensitivitySpinner();
        if (std::string problem = unusable(spinner, edit.field); !problem.empty())
        {
            return problem;
        }
        const std::optional<double> typed = NumberSpinBox::parseText(edit.text);
        if (typed.has_value() && *typed == spinner.value())
        {
            return std::format("the drag sensitivity shows {} already", edit.text);
        }
        if (std::string problem = typeNumber(spinner, edit.field, edit.text); !problem.empty())
        {
            return problem;
        }
        return typed.has_value() && spinner.value() == *typed
                   ? std::string()
                   : std::format(
                         "the drag sensitivity takes 0.05 to 5, not {} (a stored value "
                         "above 5 stops OpenRocket's Preferences from opening: bug 124)",
                         edit.text);
    }
    return std::format("the Graphics page has no field {}", edit.field);
}

std::string DesignView3DScenario::newWindow()
{
    const WindowManager& windows = m_windows->windows();
    const std::size_t    before  = windows.windowCount();
    if (std::string problem = triggerAction(scenarioWindow().menus().newAction(), "File > New");
        !problem.empty())
    {
        return problem;
    }
    settle();
    const MainWindow* made = nullptr;
    for (const MainWindow* const open : windows.windows())
    {
        if (open != &scenarioWindow())
        {
            made = open;
        }
    }
    if (windows.windowCount() != before + 1 || made == nullptr)
    {
        return std::format("{} windows after File > New, not {}", windows.windowCount(),
                           before + 1);
    }
    m_newWindowViews = viewItems(rocketPanelOf(*made).viewSelector());
    if (std::string problem =
            triggerAction(made->menus().closeAction(), "File > Close design of the new window");
        !problem.empty())
    {
        return problem;
    }
    settleAndDelete();
    if (windows.windowCount() != before || window() == nullptr)
    {
        return "File > Close design of the new window closed another one";
    }
    return {};
}

// ================================================================== View settings' 3D controls

std::string DesignView3DScenario::displayEdit(DisplaySettingsDialog& dialog,
                                              const GuiDisplayEdit&  edit)
{
    switch (edit.kind)
    {
        case GuiDisplayEditKind::COLOR:
        case GuiDisplayEditKind::RESET:
        {
            const std::optional<Item> item = threeDColorItem(edit.field);
            if (!item.has_value())
            {
                return DesignTabScenario::displayEdit(dialog, edit);
            }
            const bool       color = edit.kind == GuiDisplayEditKind::COLOR;
            QAbstractButton& button =
                color ? static_cast<QAbstractButton&>(dialog.colorButton(*item))
                      : static_cast<QAbstractButton&>(dialog.resetButton(*item));
            if (std::string problem = bringIntoView(button); !problem.empty())
            {
                return problem;
            }
            return color ? chooseColor(button, edit.color, edit.field) : click(button, edit.field);
        }
        case GuiDisplayEditKind::ITEM:
        {
            if (edit.field != "renderQualityCombo")
            {
                return std::format("the display settings have no combo box {}", edit.field);
            }
            QComboBox&               combo = dialog.renderQualityCombo();
            const std::optional<int> index = qualityItemIndex(combo, edit.item);
            if (!index.has_value())
            {
                return std::format("the level of detail has no item {}", edit.item);
            }
            if (std::string problem = bringIntoView(combo); !problem.empty())
            {
                return problem;
            }
            if (std::string problem = unusable(combo, edit.field); !problem.empty())
            {
                return problem;
            }
            return chooseComboItem(combo, *index, edit.field);
        }
        case GuiDisplayEditKind::CHECK:
        {
            const std::optional<DisplaySettingsDialog::Check> check = threeDCheck(edit.field);
            if (!check.has_value())
            {
                return std::format("the display settings have no check box {}", edit.field);
            }
            QCheckBox& box = dialog.checkBox(*check);
            if (std::string problem = bringIntoView(box); !problem.empty())
            {
                return problem;
            }
            return setChecked(box, edit.checked, edit.field);
        }
        case GuiDisplayEditKind::SAVE_AS_DEFAULT:
            return DesignTabScenario::displayEdit(dialog, edit);
    }
    QTROCKET_UNREACHABLE();
}

GuiDisplaySettingsState DesignView3DScenario::displaySettingsState(
    const DisplaySettingsDialog& dialog) const
{
    using Check                   = DisplaySettingsDialog::Check;
    GuiDisplaySettingsState state = DesignTabScenario::displaySettingsState(dialog);
    const QComboBox&        combo = dialog.renderQualityCombo();
    state.view3D                  = GuiDisplay3DState{
        .background3D      = rgba(dialog.colorButton(Item::BACKGROUND_3D).selectedColor()),
        .text3D            = rgba(dialog.colorButton(Item::TEXT_3D).selectedColor()),
        .resetBackground3D = dialog.resetButton(Item::BACKGROUND_3D).isEnabled(),
        .resetText3D       = dialog.resetButton(Item::TEXT_3D).isEnabled(),
        .renderingEnabled  = groupEnabled(
            dialog, "3D Rendering box", combo.isEnabled(),
            std::array{Check::RENDER_SHADOWS, Check::AMBIENT_OCCLUSION, Check::ROUGHNESS}),
        .quality          = qualityItemName(combo, combo.currentIndex()),
        .shadows          = dialog.isChecked(Check::RENDER_SHADOWS),
        .ambientOcclusion = dialog.isChecked(Check::AMBIENT_OCCLUSION),
        .roughness        = dialog.isChecked(Check::ROUGHNESS),
        .advancedEnabled =
            groupEnabled(dialog, "Advanced tab", dialog.checkBox(Check::ORIGIN_AXES).isEnabled(),
                         std::array{Check::LIGHT_VISUALIZERS, Check::CAMERA_POINT_OF_INTEREST,
                                    Check::ROTATE_ROCKET_ON_DRAG, Check::SCALE_CARETS}),
        .originAxes            = dialog.isChecked(Check::ORIGIN_AXES),
        .lightVisualizers      = dialog.isChecked(Check::LIGHT_VISUALIZERS),
        .cameraPointOfInterest = dialog.isChecked(Check::CAMERA_POINT_OF_INTEREST),
        .rotateRocketOnDrag    = dialog.isChecked(Check::ROTATE_ROCKET_ON_DRAG),
        .scaleCarets           = dialog.isChecked(Check::SCALE_CARETS)};
    return state;
}

}  // namespace QtRocket::Gui::Test

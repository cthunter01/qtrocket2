#include "exit/DesignTabScenario.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <format>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include <QAbstractButton>
#include <QAction>
#include <QCheckBox>
#include <QColor>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QLabel>
#include <QLineEdit>
#include <QList>
#include <QListWidget>
#include <QListWidgetItem>
#include <QModelIndex>
#include <QObject>
#include <QPoint>
#include <QPointer>
#include <QPushButton>
#include <QString>
#include <QStyle>
#include <QStyleOptionViewItem>
#include <QTabWidget>
#include <QTableView>
#include <QTest>
#include <QVariant>
#include <QWidget>
#include <Qt>

#include "NextModalDialog.h"
#include "QtRocket/document/DecalImage.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/app/ApplicationContext.h"
#include "QtRocket/gui/app/ApplicationSession.h"
#include "QtRocket/gui/binding/DoubleBinding.h"
#include "QtRocket/gui/binding/EnumBinding.h"
#include "QtRocket/gui/configdialog/AppearancePanel.h"
#include "QtRocket/gui/configdialog/ComponentConfigDialog.h"
#include "QtRocket/gui/configdialog/FreeformFinSetConfig.h"
#include "QtRocket/gui/configdialog/RocketComponentConfig.h"
#include "QtRocket/gui/dialogs/CustomMaterialDialog.h"
#include "QtRocket/gui/dialogs/DetailDialog.h"
#include "QtRocket/gui/dialogs/DisplaySettingsDialog.h"
#include "QtRocket/gui/dialogs/ExportDecalSelectionDialog.h"
#include "QtRocket/gui/dialogs/MaterialEditPanel.h"
#include "QtRocket/gui/dialogs/MaterialTableModel.h"
#include "QtRocket/gui/dialogs/OptionDialog.h"
#include "QtRocket/gui/dialogs/PreferencesDialog.h"
#include "QtRocket/gui/dialogs/ScaleDialog.h"
#include "QtRocket/gui/figure/DesignViewColors.h"
#include "QtRocket/gui/figure/RocketPanel.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/WindowManager.h"
#include "QtRocket/gui/settings/GuiPreferenceKeys.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/PreferencesTab.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/ColorChooserButton.h"
#include "QtRocket/gui/widgets/DecalListModel.h"
#include "QtRocket/gui/widgets/EnumComboBox.h"
#include "QtRocket/gui/widgets/MaterialComboBox.h"
#include "QtRocket/gui/widgets/TextureComboBox.h"
#include "QtRocket/gui/widgets/UnitSelector.h"
#include "QtRocket/gui/widgets/UnitSpinBox.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/material/MaterialDatabase.h"
#include "QtRocket/material/MaterialGroup.h"
#include "QtRocket/material/MaterialStorage.h"
#include "QtRocket/preferences/DocumentPreferences.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/rocket/Decal.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "QtRocket/util/LineStyle.h"
#include "QtRocket/util/Sha256.h"
#include "QtRocket/util/Strings.h"
#include "ScriptedUserPrompts.h"
#include "dialogs/PreferencesPageTranscript.h"
#include "exit/DesignTabPrompts.h"
#include "exit/FromScratchScenario.h"
#include "exit/ScenarioInput.h"
#include "exit/SimulationsScenario.h"
#include "goldens/GoldenGuiReference.h"

namespace QtRocket::Gui::Test
{

namespace
{

using QtRocket::Test::GuiAppearanceEdit;
using QtRocket::Test::GuiAppearanceField;
using QtRocket::Test::GuiAppearanceValue;
using QtRocket::Test::GuiColorAnswer;
using QtRocket::Test::GuiConfirmAnswer;
using QtRocket::Test::GuiCustomMaterialAnswer;
using QtRocket::Test::GuiCustomMaterialState;
using QtRocket::Test::GuiDesignTabState;
using QtRocket::Test::GuiDisplayEdit;
using QtRocket::Test::GuiDisplayEditKind;
using QtRocket::Test::GuiDisplaySettingsAnswer;
using QtRocket::Test::GuiDisplaySettingsState;
using QtRocket::Test::GuiExportDecalsAnswer;
using QtRocket::Test::GuiExportedFile;
using QtRocket::Test::GuiFileAnswer;
using QtRocket::Test::GuiMaterialsAction;
using QtRocket::Test::GuiMaterialsActionKind;
using QtRocket::Test::GuiMaterialsPageState;
using QtRocket::Test::GuiQuestion;
using QtRocket::Test::GuiQuestionKind;
using QtRocket::Test::GuiScaleAnswer;
using QtRocket::Test::GuiScaleDialogState;
using QtRocket::Test::GuiScenarioStep;
using QtRocket::Test::GuiStepKind;
using QtRocket::Test::GuiStepRecord;
using QtRocket::Test::GuiTypedValue;
using ScenarioInput::activateWindowOf;
using ScenarioInput::bringIntoView;
using ScenarioInput::click;
using ScenarioInput::settle;
using ScenarioInput::settleAndDelete;
using ScenarioInput::shortClassName;
using ScenarioInput::showTab;
using ScenarioInput::triggerAction;
using ScenarioInput::typeText;
using ScenarioInput::typeValue;
using ScenarioInput::unclickable;
using Side       = AppearancePanel::Side;
using ScaleScope = UserPrompts::ScaleScope;

/// The name of the export directory in the scenario's directory.
constexpr std::string_view kExportDirectoryName = "exports";

/// The ids of the scale dialog's scopes in the records, in ScaleScope's order.
constexpr std::array<std::pair<ScaleScope, std::string_view>, 3> kScaleScopes{
    std::pair{ScaleScope::ROCKET, std::string_view("rocket")},
    std::pair{ScaleScope::SUBSELECTION, std::string_view("subselection")},
    std::pair{ScaleScope::SELECTION, std::string_view("selection")}};

/// The texts of the buttons an answer to a question or a message names, as the buttons show them
/// (the tool's DesignQuestions.optionButtons() and OverwritePrompter's options).
constexpr std::array<std::pair<std::string_view, std::string_view>, 6> kConfirmButtons{
    std::pair{std::string_view("ok"), std::string_view("OK")},
    std::pair{std::string_view("cancel"), std::string_view("Cancel")},
    std::pair{std::string_view("yes"), std::string_view("Yes")},
    std::pair{std::string_view("no"), std::string_view("No")},
    std::pair{std::string_view("overwrite"), std::string_view("Overwrite")},
    std::pair{std::string_view("overwriteAll"), std::string_view("Overwrite all")}};

/// The preference nodes of the stored default styles ("Save as default style").
constexpr std::string_view kComponentColorsNode = "componentColors";
constexpr std::string_view kComponentStyleNode  = "componentStyle";

/// @p text as UTF-8.
[[nodiscard]] std::string utf8(const QString& text)
{
    return QtStrings::toUtf8(text);
}

/// The text a button shows for @p text: without its mnemonic's mark.
[[nodiscard]] std::string shownText(const QString& text)
{
    return utf8(FromScratchScenario::shownMenuText(text));
}

/// @p color as the records write a colour: [r, g, b, a].
[[nodiscard]] std::vector<int> rgba(const QColor& color)
{
    return {color.red(), color.green(), color.blue(), color.alpha()};
}

/// @p value as Java 17's Double.toString writes it.
[[nodiscard]] std::string javaText(double value)
{
    return Strings::javaDoubleToString(value);
}

/// The id of @p scope in the records.
[[nodiscard]] std::string_view scaleScopeId(ScaleScope scope)
{
    for (const auto& [value, id] : kScaleScopes)
    {
        if (value == scope)
        {
            return id;
        }
    }
    QTROCKET_UNREACHABLE();
}

/// The text of the button an answer names; empty for another name.
[[nodiscard]] std::string_view confirmButtonText(std::string_view button)
{
    for (const auto& [name, text] : kConfirmButtons)
    {
        if (name == button)
        {
            return text;
        }
    }
    return {};
}

/// The failure of an answer whose button @p button left @p dialog open (the tool's answerInLoop():
/// a dialog its answer does not close fails the step).
[[nodiscard]] std::string leftOpen(std::string_view button, const QWidget& dialog)
{
    return std::format("the answer's {} left the dialog '{}' open", button,
                       utf8(dialog.windowTitle()));
}

/// Closes @p dialog, a dialog of a failed answer, so that the operation goes on.
void rejectDialog(QWidget& dialog)
{
    if (auto* const shown = qobject_cast<QDialog*>(&dialog); shown != nullptr)
    {
        shown->reject();
    }
}

/// A click on @p box when it is not in the state @p checked, which must then be its state; a box
/// in that state already is refused (the edit would check nothing). What went wrong, or "".
[[nodiscard]] std::string setChecked(QCheckBox& box, bool checked, std::string_view name)
{
    if (box.isChecked() == checked)
    {
        return std::format("the box {} is {} already", name, checked ? "ticked" : "unticked");
    }
    if (std::string problem = click(box, name); !problem.empty())
    {
        return problem;
    }
    settle();
    return box.isChecked() == checked ? std::string()
                                      : std::format("the box {} stays {} after a click", name,
                                                    box.isChecked() ? "ticked" : "unticked");
}

/// Chooses the item @p index of @p combo, named @p name, as a user does (Test::chooseItem()); an
/// item shown already is refused. What went wrong, or "".
[[nodiscard]] std::string chooseComboItem(QComboBox& combo, int index, std::string_view name)
{
    if (combo.currentIndex() == index)
    {
        return std::format("the combo box {} shows that item already", name);
    }
    if (!activateWindowOf(combo))
    {
        return std::format("the window of the combo box {} does not become active", name);
    }
    chooseItem(combo, index);
    settle();
    return combo.currentIndex() == index
               ? std::string()
               : std::format("the combo box {} shows another item after its choice", name);
}

/// The item of the enum combo box @p combo whose value is named @p item by @p nameOf (after the
/// null item of a binding that has one: EnumComboBox shows it first); nullopt when it has none (or
/// is no combo box of E).
template <class E>
[[nodiscard]] std::optional<int> enumItemIndex(const EnumComboBox& combo, std::string_view item,
                                               std::string_view (*nameOf)(E))
{
    const std::shared_ptr<EnumBinding<E>> binding = combo.enumBinding<E>();
    if (binding == nullptr)
    {
        return std::nullopt;
    }
    for (int index = 0; index < binding->size(); ++index)
    {
        if (const std::optional<E> value = binding->elementAt(index);
            value.has_value() && nameOf(*value) == item)
        {
            return binding->hasNullItem() ? index + 1 : index;
        }
    }
    return std::nullopt;
}

/// The item of the Appearance tab's combo box @p combo named @p field that the edit's @p item
/// names (see DesignTabScenario); nullopt when it has none.
[[nodiscard]] std::optional<int> appearanceItemIndex(QComboBox& combo, std::string_view field,
                                                     const std::optional<std::string>& item)
{
    if (field == "edgesComboBox")
    {
        // AppearancePanel: index 0 the outside, 1 the inside.
        if (item == "outside")
        {
            return 0;
        }
        return item == "inside" ? std::optional<int>(1) : std::nullopt;
    }
    if (const auto* const texture = qobject_cast<const TextureComboBox*>(&combo);
        texture != nullptr)
    {
        const DecalListModel& model = texture->decalModel();
        if (!item.has_value())
        {
            return 0;
        }
        for (int row = 1; row < model.rowCount(); ++row)
        {
            if (const std::shared_ptr<DecalImage> image = model.imageAt(row);
                image != nullptr && image->getName() == *item)
            {
                return row;
            }
        }
        return std::nullopt;
    }
    const auto* const enumCombo = qobject_cast<const EnumComboBox*>(&combo);
    if (enumCombo == nullptr || !item.has_value())
    {
        return std::nullopt;
    }
    if (field == "LineStyle")
    {
        return enumItemIndex<LineStyle>(*enumCombo, *item, lineStyleName);
    }
    return enumItemIndex<Decal::EdgeMode>(*enumCombo, *item, edgeModeName);
}

/// The unit selector of the number field @p field of @p section; null for a field without one.
[[nodiscard]] UnitSelector* sectionUnitSelector(const AppearancePanel::Section& section,
                                                std::string_view                field)
{
    if (field == "Shine")
    {
        return section.shineUnit;
    }
    if (field == "Opacity")
    {
        return section.opacityUnit;
    }
    return field == "Rotation" ? section.rotationUnit : nullptr;
}

/// The one widget of class W named @p name below @p root; null when there is none or more.
template <class W>
[[nodiscard]] W* namedChild(const QWidget& root, std::string_view name)
{
    const QList<W*> found = root.findChildren<W*>(QtStrings::fromUtf8(name));
    return found.size() == 1 ? found.front() : nullptr;
}

/// What the scale dialog @p dialog shows, as the records hold it.
[[nodiscard]] GuiScaleDialogState scaleState(const ScaleDialog& dialog)
{
    GuiScaleDialogState state;
    const QComboBox&    scopes = dialog.selectionOption();
    for (int index = 0; index < scopes.count(); ++index)
    {
        state.scopes.emplace_back(
            scaleScopeId(static_cast<ScaleScope>(scopes.itemData(index).toInt())));
    }
    state.scope        = std::string(scaleScopeId(dialog.scope()));
    state.multiplier   = javaText(dialog.multiplier()->value());
    state.from         = javaText(dialog.fromField()->value());
    state.to           = javaText(dialog.toField()->value());
    state.massEnabled  = dialog.scaleMassValues().isEnabled();
    state.scaleMass    = dialog.scaleMassValues().isChecked();
    state.scaleOffsets = dialog.scaleOffsets().isChecked();
    return state;
}

/// The type of the item @p index of the custom material dialog's type box @p box.
[[nodiscard]] Material::Type typeItem(const QComboBox& box, int index)
{
    return static_cast<Material::Type>(box.itemData(index).toInt());
}

/// The group of the item @p index of the custom material dialog's group box @p box.
[[nodiscard]] MaterialGroup groupItem(const QComboBox& box, int index)
{
    return static_cast<MaterialGroup>(box.itemData(index).toInt());
}

/// What the custom material dialog @p dialog shows, as the records hold it.
[[nodiscard]] GuiCustomMaterialState customMaterialState(const CustomMaterialDialog& dialog)
{
    GuiCustomMaterialState state;
    state.name = utf8(dialog.nameField().text());
    if (const QComboBox* const types = dialog.typeBox(); types != nullptr)
    {
        state.type = std::string(toString(typeItem(*types, types->currentIndex())));
        for (int index = 0; index < types->count(); ++index)
        {
            state.types.emplace_back(toString(typeItem(*types, index)));
        }
    }
    else
    {
        state.type = std::string(toString(dialog.materialType()));
    }
    const DoubleBinding& density = *dialog.densityBinding();
    const DoubleBinding& shear   = *dialog.shearModulusBinding();
    state.density                = javaText(density.value());
    state.densityUnit            = density.getCurrentUnit().getUnit();
    state.shearModulus           = javaText(shear.value());
    state.shearModulusUnit       = shear.getCurrentUnit().getUnit();
    const QComboBox& groups      = dialog.groupBox();
    state.group = std::string(databaseString(groupItem(groups, groups.currentIndex())));
    if (const QCheckBox* const add = dialog.addBox(); add != nullptr)
    {
        state.addToDatabase = add->isChecked();
    }
    return state;
}

/// What the Materials page @p page shows, as the records hold it: the texts of the rows of the
/// user-defined materials, the selected row's material, the buttons' states.
[[nodiscard]] GuiMaterialsPageState materialsPageState(const MaterialEditPanel& page)
{
    GuiMaterialsPageState     state;
    const MaterialTableModel& model = page.model();
    for (int row = 0; row < model.rowCount(); ++row)
    {
        if (!model.material(row).isUserDefined())
        {
            continue;
        }
        std::vector<std::string> cells;
        cells.reserve(MaterialTableModel::kColumnCount);
        for (int column = 0; column < MaterialTableModel::kColumnCount; ++column)
        {
            cells.push_back(utf8(model.cellText(row, column)));
        }
        state.userRows.push_back(std::move(cells));
    }
    if (const std::optional<Material> selected = page.selectedMaterial(); selected.has_value())
    {
        state.selected = selected->getName();
    }
    state.buttons = {{"new", page.addButton().isEnabled()},
                     {"edit", page.editButton().isEnabled()},
                     {"delete", page.deleteButton().isEnabled()},
                     {"revertAll", page.revertButton().isEnabled()}};
    return state;
}

/// What the display settings dialog @p dialog shows, as the records hold it.
[[nodiscard]] GuiDisplaySettingsState displaySettingsState(const DisplaySettingsDialog& dialog)
{
    using Item = DesignViewColors::Item;
    return {.background      = rgba(dialog.colorButton(Item::BACKGROUND_2D).selectedColor()),
            .text            = rgba(dialog.colorButton(Item::TEXT_2D).selectedColor()),
            .resetBackground = dialog.resetButton(Item::BACKGROUND_2D).isEnabled(),
            .resetText       = dialog.resetButton(Item::TEXT_2D).isEnabled(),
            .view3D          = std::nullopt};
}

/// The decal images the rows of the decal selection's @p list stand for, as their names, in the
/// rows' order: for each row the decal of @p document whose file name the row shows
/// (ExportDecalSelectionDialog::fileNameOf(), the row's text; the scenario's images have distinct
/// file names, bug 66), as the tool records the rows of OpenRocket's dialog (its list model's
/// images). A row that shows the file name of no decal image, or of several, sets @p problem and
/// is named by its text.
[[nodiscard]] std::vector<std::string> listedDecalNames(const QListWidget&        list,
                                                        const OpenRocketDocument& document,
                                                        std::string&              problem)
{
    std::vector<std::string> names;
    for (int row = 0; row < list.count(); ++row)
    {
        const QString            text = list.item(row)->text();
        std::vector<std::string> shown;
        for (const std::shared_ptr<DecalImage>& decal : document.getDecalList())
        {
            if (ExportDecalSelectionDialog::fileNameOf(*decal) == text)
            {
                shown.push_back(decal->getName());
            }
        }
        if (shown.size() != 1)
        {
            problem = std::format(
                "the decal selection's row {} shows '{}', the file name of {} decal images", row,
                utf8(text), shown.size());
            names.push_back(utf8(text));
            continue;
        }
        names.push_back(shown.front());
    }
    return names;
}

/// The names of the decals @p names lists whose rows of @p list are ticked, in the rows' order.
[[nodiscard]] std::vector<std::string> tickedDecals(const QListWidget&              list,
                                                    const std::vector<std::string>& names)
{
    std::vector<std::string> ticked;
    for (int row = 0; row < list.count() && std::cmp_less(row, names.size()); ++row)
    {
        if (list.item(row)->checkState() == Qt::Checked)
        {
            ticked.push_back(names[static_cast<std::size_t>(row)]);
        }
    }
    return ticked;
}

/// Where a user clicks the check box of the row @p row of @p list: the style's check indicator.
[[nodiscard]] QPoint checkIndicatorCenter(const QListWidget& list, int row)
{
    const QListWidgetItem* const item = list.item(row);
    QStyleOptionViewItem         option;
    option.initFrom(list.viewport());
    option.rect       = list.visualItemRect(item);
    option.features   = QStyleOptionViewItem::HasCheckIndicator | QStyleOptionViewItem::HasDisplay;
    option.checkState = item->checkState();
    option.text       = item->text();
    option.displayAlignment = Qt::AlignLeft | Qt::AlignVCenter;
    option.widget           = &list;
    return list.style()
        ->subElementRect(QStyle::SE_ItemViewItemCheckIndicator, &option, &list)
        .center();
}

/// The files below @p directory as the records hold them, sorted by path.
[[nodiscard]] std::vector<GuiExportedFile> exportedFiles(const std::filesystem::path& directory)
{
    std::vector<GuiExportedFile> files;
    std::error_code              error;
    if (!std::filesystem::is_directory(directory, error))
    {
        return files;
    }
    for (const std::filesystem::directory_entry& entry :
         std::filesystem::recursive_directory_iterator(directory, error))
    {
        if (!entry.is_regular_file(error))
        {
            continue;
        }
        // The path below the directory, '/' between its names on every system.
        std::string name;
        for (const std::filesystem::path& part : entry.path().lexically_relative(directory))
        {
            name += (name.empty() ? "" : "/") + pathToUtf8(part);
        }
        const Result<std::vector<std::byte>> bytes = readFile(entry.path());
        files.push_back({.file   = std::move(name),
                         .size   = bytes.has_value() ? bytes->size() : 0,
                         .sha256 = bytes.has_value() ? sha256Hex(*bytes) : bytes.error().message});
    }
    std::ranges::sort(files, {}, &GuiExportedFile::file);
    return files;
}

/// The keys of the preference node @p node of @p preferences with their stored texts; none when
/// the node does not exist.
[[nodiscard]] std::map<std::string, std::string, std::less<>> nodeValues(
    const Preferences& preferences, std::string_view node)
{
    std::map<std::string, std::string, std::less<>> values;
    if (const Preferences* const found = preferences.findNode(node); found != nullptr)
    {
        for (const std::string& key : found->keys())
        {
            values.emplace(key, found->get(key).value_or(std::string()));
        }
    }
    return values;
}

/// The document preference @p key of @p preferences as stored; nullopt when absent.
[[nodiscard]] std::optional<std::string> storedText(const DocumentPreferences& preferences,
                                                    std::string_view           key)
{
    if (!preferences.contains(key))
    {
        return std::nullopt;
    }
    return preferences.getString(key, "");
}

/// The type @p type ("BULK", "SURFACE", "LINE") chosen in the type box of the custom material
/// dialog @p dialog; what went wrong, or "".
[[nodiscard]] std::string chooseMaterialType(const CustomMaterialDialog& dialog,
                                             std::string_view            type)
{
    QComboBox* const types = dialog.typeBox();
    for (int item = 0; types != nullptr && item < types->count(); ++item)
    {
        if (toString(typeItem(*types, item)) == type)
        {
            return chooseComboItem(*types, item, "typeBox");
        }
    }
    return std::format("the custom material dialog offers no type {}", type);
}

/// The group named @p group in the databases ("Custom", "Plastics", ...) chosen in the group box
/// of the custom material dialog @p dialog; what went wrong, or "".
[[nodiscard]] std::string chooseMaterialGroup(const CustomMaterialDialog& dialog,
                                              std::string_view            group)
{
    QComboBox& groups = dialog.groupBox();
    for (int item = 0; item < groups.count(); ++item)
    {
        if (databaseString(groupItem(groups, item)) == group)
        {
            return chooseComboItem(groups, item, "groupBox");
        }
    }
    return std::format("the custom material dialog offers no group {}", group);
}

/// The section of the side @p edit names ("outside" or "inside") of @p panel; null with what
/// went wrong in @p problem when the edit names no side or the panel has no such section.
[[nodiscard]] const AppearancePanel::Section* appearanceSection(const AppearancePanel&   panel,
                                                                const GuiAppearanceEdit& edit,
                                                                std::string&             problem)
{
    if (edit.side != "outside" && edit.side != "inside")
    {
        problem = std::format("the field {} needs its side, outside or inside", edit.field);
        return nullptr;
    }
    const Side side = edit.side == "inside" ? Side::INSIDE : Side::OUTSIDE;
    if (!panel.hasSection(side))
    {
        problem = std::format("the Appearance tab has no {} section", edit.side);
        return nullptr;
    }
    return &panel.section(side);
}

/// Forgets the observers of @p prompts when the step ends (DesignTabScenario::perform()).
class ObserverScope
{
public:
    explicit ObserverScope(DesignTabPrompts& prompts) noexcept : m_prompts(&prompts) { }
    ~ObserverScope()
    {
        m_prompts->setColorObserver({});
        m_prompts->setDesignOpenFileObserver({});
        m_prompts->setSaveFileObserver({});
    }
    ObserverScope(const ObserverScope&)            = delete;
    ObserverScope& operator=(const ObserverScope&) = delete;
    ObserverScope(ObserverScope&&)                 = delete;
    ObserverScope& operator=(ObserverScope&&)      = delete;

private:
    DesignTabPrompts* m_prompts;
};

}  // namespace

// ================================================================================ the scenario

DesignTabScenario::DesignTabScenario(const std::filesystem::path& directory)
  : SimulationsScenario(
        directory,
        [](UserPrompts& scripted) { return std::make_unique<DesignTabPrompts>(scripted); }),
    m_designPrompts(dynamic_cast<DesignTabPrompts*>(&scenarioPrompts())),
    m_exportDirectory(directory / std::filesystem::path(kExportDirectoryName))
{
    QTROCKET_ASSERT(m_designPrompts != nullptr);
    std::error_code error;
    std::filesystem::create_directories(m_exportDirectory, error);
    QTROCKET_ASSERT(!error);
}

DesignTabScenario::~DesignTabScenario()
{
    // The application's questions go with the application, after this object.
    m_designPrompts->setColorObserver({});
    m_designPrompts->setDesignOpenFileObserver({});
    m_designPrompts->setSaveFileObserver({});
    static_cast<void>(m_designPrompts->takeUnusedDesignAnswers());
}

GuiStepRecord DesignTabScenario::record(const GuiScenarioStep& step) const
{
    GuiStepRecord           record = SimulationsScenario::record(step);
    const MainWindow* const shown  = window();
    if (shown == nullptr)
    {
        return record;
    }
    if (QtRocket::Test::isGuiDesignStep(step.kind))
    {
        record.questions = stepQuestions();
        record.clipboardText.reset();
    }
    record.designTab = designTabState(*shown, session().context().services(), m_exportDirectory);
    return record;
}

GuiDesignTabState DesignTabScenario::designTabState(const MainWindow&            window,
                                                    const GuiServices&           services,
                                                    const std::filesystem::path& exports)
{
    GuiDesignTabState         state;
    const OpenRocketDocument& document = window.document();
    for (const Material& material : document.getDocumentMaterials().allMaterials())
    {
        state.documentMaterials.push_back(material.toStorableString());
    }
    const MaterialStorage& application = services.materials();
    for (const MaterialDatabase* const database :
         {&application.bulkMaterials(), &application.surfaceMaterials(),
          &application.lineMaterials()})
    {
        for (const Material& material : *database)
        {
            if (material.isUserDefined())
            {
                state.userMaterials.push_back(material.toStorableString());
            }
        }
    }
    const Preferences& preferences                 = services.preferences();
    state.componentColors                          = nodeValues(preferences, kComponentColorsNode);
    state.componentStyle                           = nodeValues(preferences, kComponentStyleNode);
    const DocumentPreferences& documentPreferences = document.getDocumentPreferences();
    state.documentBackground =
        storedText(documentPreferences, DocumentPreferences::kPref2DBackgroundColor);
    state.documentText = storedText(documentPreferences, DocumentPreferences::kPref2DTextColor);
    state.applicationBackground = preferences.get(GuiPreferenceKeys::kDefault2dBackgroundColor);
    state.applicationText       = preferences.get(GuiPreferenceKeys::kDefault2dTextColor);
    state.exportDecalsEnabled   = window.menus().exportDecalAction()->isEnabled();
    state.exportedFiles         = exportedFiles(exports);
    return state;
}

std::string DesignTabScenario::perform(const GuiScenarioStep& step)
{
    if (!QtRocket::Test::isGuiDesignStep(step.kind))
    {
        return SimulationsScenario::perform(step);
    }
    beginStep(step);
    m_problem.clear();
    m_unanswered = 0;
    m_textureFile.reset();
    m_saveChooser.reset();
    if (window() == nullptr)
    {
        return "the scenario's window is not open";
    }
    const ObserverScope observers(*m_designPrompts);
    m_designPrompts->setColorObserver(
        [this](const QColor& initial, const QString& title, const std::optional<QColor>& answer) {
            colorAsked(initial, title, answer);
        });
    m_designPrompts->setDesignOpenFileObserver(
        [this](const UserPrompts::OpenFileRequest& request) { openFileAsked(request); });
    m_designPrompts->setSaveFileObserver(
        [this](const UserPrompts::SaveFileRequest& request) { saveFileAsked(request); });
    std::string problem;
    switch (step.kind)
    {
        case GuiStepKind::APPEARANCE:
            problem = appearance(step);
            break;
        case GuiStepKind::ADD_CUSTOM_MATERIAL:
            problem = addCustomMaterial(step);
            break;
        case GuiStepKind::SCALE_FIN:
            problem = scaleFin(step);
            break;
        case GuiStepKind::SELECT_SAME_COLOR:
            problem = selectSameColor();
            break;
        case GuiStepKind::SCALE:
            problem = scale(step);
            break;
        case GuiStepKind::MATERIALS:
            problem = materials(step);
            break;
        case GuiStepKind::VIEW_SETTINGS:
            problem = viewSettings(step);
            break;
        default:
            problem = exportDecals(step);
            break;
    }
    if (problem.empty() && m_unanswered != 0)
    {
        problem = "the step asked for a colour or a file it has no answer for";
    }
    if (problem.empty() && m_textureFile.has_value())
    {
        problem = "no file chooser took the answer for the file " + m_textureFile->file;
    }
    if (problem.empty() && m_saveChooser.has_value())
    {
        problem = "no save chooser took its answer";
    }
    return problem;
}

// =================================================================================== the steps

template <class Action>
std::string DesignTabScenario::withAnswers(Action action)
{
    const std::size_t unanswered = m_designPrompts->unansweredDesignQuestions();
    std::string       problem    = action();
    settleAndDelete();
    if (problem.empty() && m_designPrompts->unansweredDesignQuestions() != unanswered)
    {
        problem = "a question came that the step has no answer for";
    }
    if (const std::vector<std::string> unused = m_designPrompts->takeUnusedDesignAnswers();
        problem.empty() && !unused.empty())
    {
        problem = "no dialog took " + unused.front();
    }
    if (problem.empty())
    {
        problem = m_problem;
    }
    return problem;
}

const RocketComponentConfig* DesignTabScenario::openConfiguration(std::string& problem)
{
    if (!ComponentConfigDialog::isDialogVisible())
    {
        problem = "no configuration dialog is open";
        return nullptr;
    }
    return &ComponentConfigDialog::dialog()->configurator();
}

std::string DesignTabScenario::appearance(const GuiScenarioStep& step)
{
    std::string                        problem;
    const RocketComponentConfig* const config = openConfiguration(problem);
    if (config == nullptr)
    {
        return problem;
    }
    AppearancePanel* const panel = config->appearancePanel();
    if (panel == nullptr)
    {
        return "the configuration dialog has no Appearance tab";
    }
    if (!step.appearance.has_value())
    {
        return "the step has no edit";
    }
    if (std::string shown = bringIntoView(*panel); !shown.empty())
    {
        return shown;
    }
    return appearanceEdit(*panel, *step.appearance);
}

std::string DesignTabScenario::appearanceEdit(AppearancePanel& panel, const GuiAppearanceEdit& edit)
{
    const GuiAppearanceField* const field = QtRocket::Test::guiAppearanceField(edit.field);
    if (field == nullptr)
    {
        return std::format("the Appearance tab has no field {}", edit.field);
    }
    std::string                           problem;
    const AppearancePanel::Section* const section =
        field->sided ? appearanceSection(panel, edit, problem) : nullptr;
    if (!problem.empty())
    {
        return problem;
    }
    const QWidget& root = section != nullptr ? *section->panel : panel;
    // A number field's spin box, unit selector and slider share its name.
    QWidget* const widget = field->value == GuiAppearanceValue::TEXT
                                ? namedChild<UnitSpinBox>(root, edit.field)
                                : namedChild<QWidget>(root, edit.field);
    if (widget == nullptr)
    {
        return std::format("the Appearance tab has no one widget {}", edit.field);
    }
    if (std::string shown = bringIntoView(*widget); !shown.empty())
    {
        return shown;
    }
    if (!widget->isVisible() || !widget->isEnabled())
    {
        return std::format("the field {} is not shown, or disabled", edit.field);
    }
    problem = appearanceValue(*widget, field->value, section, edit);
    settle();
    return problem;
}

std::string DesignTabScenario::appearanceValue(QWidget& widget, GuiAppearanceValue value,
                                               const AppearancePanel::Section* section,
                                               const GuiAppearanceEdit&        edit)
{
    auto* const button = qobject_cast<QAbstractButton*>(&widget);
    switch (value)
    {
        case GuiAppearanceValue::CHECKED:
        {
            auto* const box = qobject_cast<QCheckBox*>(&widget);
            return box == nullptr ? std::format("{} is no check box", edit.field)
                                  : setChecked(*box, edit.checked, edit.field);
        }
        case GuiAppearanceValue::ITEM:
        {
            auto* const              combo = qobject_cast<QComboBox*>(&widget);
            const std::optional<int> index =
                combo == nullptr ? std::nullopt
                                 : appearanceItemIndex(*combo, edit.field, edit.item);
            return !index.has_value() ? std::format("the combo box {} offers no {}", edit.field,
                                                    edit.item.value_or("<none>"))
                                      : chooseComboItem(*combo, *index, edit.field);
        }
        case GuiAppearanceValue::TEXT:
        {
            auto* const spinBox = qobject_cast<UnitSpinBox*>(&widget);
            return spinBox == nullptr || section == nullptr
                       ? std::format("{} is no number field of a section", edit.field)
                       : typeValue(*spinBox, sectionUnitSelector(*section, edit.field), edit.unit,
                                   edit.text, edit.field);
        }
        case GuiAppearanceValue::COLOR:
        case GuiAppearanceValue::FILE:
        case GuiAppearanceValue::CLICK:
            break;
    }
    if (button == nullptr)
    {
        return std::format("{} is no button", edit.field);
    }
    if (value == GuiAppearanceValue::COLOR)
    {
        return chooseColor(*button, edit.color, edit.field);
    }
    return value == GuiAppearanceValue::FILE ? chooseFile(*button, edit.file)
                                             : click(*button, edit.field);
}

std::string DesignTabScenario::chooseColor(QAbstractButton& button, const GuiColorAnswer& answer,
                                           std::string_view name)
{
    if (std::string refused = unclickable(button, name); !refused.empty())
    {
        return refused;
    }
    std::optional<QColor> chosen;
    if (answer.button == "ok")
    {
        if (!answer.rgb.has_value())
        {
            return "the colour chooser's ok needs a colour";
        }
        chosen = QColor((*answer.rgb)[0], (*answer.rgb)[1], (*answer.rgb)[2]);
    }
    else if (answer.button != "cancel")
    {
        return "the colour chooser's buttons are ok and cancel";
    }
    const std::size_t asked = static_cast<std::size_t>(
        std::ranges::count(stepQuestions(), GuiQuestionKind::COLOR, &GuiQuestion::kind));
    prompts().answerColor(chosen);
    std::string problem = click(button, name);
    settle();
    const std::size_t now = static_cast<std::size_t>(
        std::ranges::count(stepQuestions(), GuiQuestionKind::COLOR, &GuiQuestion::kind));
    if (problem.empty() && now != asked + 1)
    {
        problem = std::format("the button {} asked for no colour", name);
    }
    return problem;
}

std::string DesignTabScenario::chooseFile(QAbstractButton& button, const GuiFileAnswer& answer)
{
    if (answer.button != "open" && answer.button != "cancel")
    {
        return "the file chooser's buttons are open and cancel";
    }
    m_textureFile       = answer;
    std::string problem = click(button, "chooseTextureBtn");
    settle();
    return problem;
}

std::string DesignTabScenario::addCustomMaterial(const GuiScenarioStep& step)
{
    std::string                        problem;
    const RocketComponentConfig* const config = openConfiguration(problem);
    if (config == nullptr)
    {
        return problem;
    }
    if (!step.customMaterial.has_value())
    {
        return "the step has no answer to the custom material dialog";
    }
    const QList<MaterialComboBox*> combos =
        config->findChildren<MaterialComboBox*>(QtStrings::fromUtf8(step.field));
    if (combos.size() != 1)
    {
        return std::format("the dialog has no one material combo box {}", step.field);
    }
    MaterialComboBox& combo = *combos.front();
    if (std::string shown = bringIntoView(combo); !shown.empty())
    {
        return shown;
    }
    if (!combo.isVisible() || !combo.isEnabled())
    {
        return std::format("the material combo box {} is not shown, or disabled", step.field);
    }
    const GuiCustomMaterialAnswer answer = *step.customMaterial;
    m_designPrompts->queueDesignAnswer(
        "the answer to the custom material dialog",
        [this, answer](QWidget& dialog) { answerCustomMaterial(dialog, answer); });
    // The popup's button, clicked without opening the popup (as the tool clicks OpenRocket's); its
    // action comes in the next turn of the event loop, after the popup closed.
    QPushButton& button = combo.addCustomMaterialButton();
    return withAnswers([&button] {
        button.click();
        return std::string();
    });
}

std::string DesignTabScenario::scaleFin(const GuiScenarioStep& step)
{
    std::string                        problem;
    const RocketComponentConfig* const config = openConfiguration(problem);
    if (config == nullptr)
    {
        return problem;
    }
    const auto* const fins = dynamic_cast<const FreeformFinSetConfig*>(config);
    if (fins == nullptr)
    {
        return "the configuration dialog is no freeform fin set's";
    }
    if (!step.scale.has_value())
    {
        return "the step has no answer to the scale dialog";
    }
    const GuiScaleAnswer answer = *step.scale;
    m_designPrompts->queueDesignAnswer(
        "the answer to the scale dialog",
        [this, answer](QWidget& dialog) { answerScale(dialog, answer); });
    QAction& action = fins->scaleFinAction();
    return withAnswers([&action] { return triggerAction(&action, "Point Actions > Scale Fin"); });
}

std::string DesignTabScenario::selectSameColor()
{
    if (scenarioWindow().selectedTab() != MainWindow::kDesignTab)
    {
        return "the window's Design tab is not shown";
    }
    QAction* const action = scenarioWindow().menus().selectSameColorAction();
    return withAnswers(
        [action] { return triggerAction(action, "Edit > Select > Components of same color"); });
}

std::string DesignTabScenario::scale(const GuiScenarioStep& step)
{
    if (scenarioWindow().selectedTab() != MainWindow::kDesignTab)
    {
        return "the window's Design tab is not shown";
    }
    if (!step.scale.has_value())
    {
        return "the step has no answer to the scale dialog";
    }
    const GuiScaleAnswer answer = *step.scale;
    m_designPrompts->queueDesignAnswer(
        "the answer to the scale dialog",
        [this, answer](QWidget& dialog) { answerScale(dialog, answer); });
    QAction* const action = scenarioWindow().menus().scaleAction();
    return withAnswers([action] { return triggerAction(action, "Edit > Scale"); });
}

std::string DesignTabScenario::materials(const GuiScenarioStep& step)
{
    if (!step.materials.has_value())
    {
        return "the step has no answer to the Materials page";
    }
    std::string problem =
        triggerAction(scenarioWindow().menus().preferencesAction(), "Edit > Preferences");
    if (!problem.empty())
    {
        return problem;
    }
    settle();
    // The dialog does not block (WindowManager::showPreferences()): it is driven here.
    PreferencesDialog* const dialog = session().windows().preferencesDialog();
    if (dialog == nullptr || !dialog->isVisible())
    {
        return "Edit > Preferences shows no Preferences dialog";
    }
    const QPointer<PreferencesDialog> alive(dialog);
    problem = showTab(*dialog->tabs(), static_cast<int>(PreferencesTab::MATERIALS));
    MaterialEditPanel* const page = dialog->materialsPage();
    if (problem.empty() && page == nullptr)
    {
        problem = "the Preferences dialog has no Materials page";
    }
    if (problem.empty())
    {
        GuiQuestion question;
        question.kind        = GuiQuestionKind::MATERIALS;
        question.title       = utf8(dialog->windowTitle());
        question.pageShown   = materialsPageState(*page);
        const std::size_t at = stepQuestions().size();
        stepQuestions().push_back(std::move(question));
        const std::vector<GuiMaterialsAction>& actions = step.materials->actions;
        for (std::size_t index = 0; index < actions.size() && problem.empty() && !alive.isNull();
             ++index)
        {
            if (problem = materialsAction(*page, actions[index]); !problem.empty())
            {
                problem = std::format("action {} of the Materials page: {}", index, problem);
            }
            settle();
        }
        if (problem.empty() && alive.isNull())
        {
            problem = "the Preferences dialog went during the page's actions";
        }
        if (problem.empty())
        {
            stepQuestions()[at].pageAnswered = materialsPageState(*page);
        }
    }
    if (problem.empty())
    {
        problem = step.materials->button == "ok"
                      ? click(*dialog->okButton(), "OK")
                      : std::string("the Preferences dialog is closed with ok (bug 82)");
        settleAndDelete();
    }
    if (PreferencesDialog* const open = alive.data(); open != nullptr && open->isVisible())
    {
        // A failure: the dialog is closed, so that the run goes on.
        problem = problem.empty() ? leftOpen("ok", *open) : problem;
        open->reject();
        settleAndDelete();
    }
    return problem;
}

std::string DesignTabScenario::materialsAction(MaterialEditPanel&        page,
                                               const GuiMaterialsAction& action)
{
    switch (action.kind)
    {
        case GuiMaterialsActionKind::SELECT_ROW:
        {
            const MaterialTableModel& model = page.model();
            for (int row = 0; row < model.rowCount(); ++row)
            {
                const Material& material = model.material(row);
                if (material.getName() != action.material ||
                    toString(material.getType()) != action.type)
                {
                    continue;
                }
                QTableView&       table = page.table();
                const QModelIndex cell  = model.index(row, 0);
                table.scrollTo(cell);
                QTest::mouseClick(table.viewport(), Qt::LeftButton, Qt::NoModifier,
                                  table.visualRect(cell).center());
                settle();
                const std::optional<Material> selected = page.selectedMaterial();
                return selected.has_value() && selected->getName() == action.material
                           ? std::string()
                           : std::format("a click on the row of {} selects another",
                                         action.material);
            }
            return std::format("the Materials page has no row {} ({})", action.material,
                               action.type);
        }
        case GuiMaterialsActionKind::NEW_MATERIAL:
        case GuiMaterialsActionKind::EDIT_MATERIAL:
        {
            const bool isNew = action.kind == GuiMaterialsActionKind::NEW_MATERIAL;
            const GuiCustomMaterialAnswer answer = action.custom;
            m_designPrompts->queueDesignAnswer(
                "the answer to the custom material dialog",
                [this, answer](QWidget& dialog) { answerCustomMaterial(dialog, answer); });
            QPushButton& button = isNew ? page.addButton() : page.editButton();
            return withAnswers([&button, isNew] { return click(button, isNew ? "New" : "Edit"); });
        }
        case GuiMaterialsActionKind::DELETE_MATERIAL:
        {
            if (action.message.has_value())
            {
                queueConfirm("the answer to the material in use message", *action.message);
            }
            QPushButton& button = page.deleteButton();
            return withAnswers([&button] { return click(button, "Delete"); });
        }
        case GuiMaterialsActionKind::REVERT_ALL:
        {
            queueConfirm("the answer to Revert all", action.revertAll);
            QPushButton& button = page.revertButton();
            return withAnswers([&button] { return click(button, "Revert all"); });
        }
    }
    QTROCKET_UNREACHABLE();
}

std::string DesignTabScenario::viewSettings(const GuiScenarioStep& step)
{
    if (!step.viewSettings.has_value())
    {
        return "the step has no answer to the display settings";
    }
    const RocketPanel* const panel = scenarioWindow().componentRocketPanel();
    if (panel == nullptr)
    {
        return "the window has no design view";
    }
    const GuiDisplaySettingsAnswer answer = *step.viewSettings;
    bool                           opened = false;
    std::string                    problem;
    {
        const NextModalDialog dialog([this, &answer, &opened](QWidget& shown) {
            opened = true;
            answerDisplaySettings(shown, answer);
        });
        QPushButton&          button = panel->configureDisplayButton();
        problem = withAnswers([&button] { return click(button, "View settings"); });
    }
    if (problem.empty() && !opened)
    {
        problem = "View settings opened no dialog";
    }
    return problem;
}

std::string DesignTabScenario::exportDecals(const GuiScenarioStep& step)
{
    if (!step.exportDecals.has_value())
    {
        return "the step has no answer to Save decal images";
    }
    const GuiExportDecalsAnswer answer = *step.exportDecals;
    m_designPrompts->queueDesignAnswer(
        "the answer to the decal selection",
        [this, answer](QWidget& dialog) { answerDecalSelection(dialog, answer); });
    m_saveChooser = answer.chooser;
    for (const GuiConfirmAnswer& overwrite : answer.overwrite)
    {
        queueConfirm("the answer to the overwrite question", overwrite);
    }
    QAction* const action = scenarioWindow().menus().exportDecalAction();
    return withAnswers([action] { return triggerAction(action, "File > Save decal images..."); });
}

void DesignTabScenario::fail(const std::string& problem)
{
    if (m_problem.empty() && !problem.empty())
    {
        m_problem = problem;
    }
}

// ================================================================================ the dialogs

void DesignTabScenario::answerScale(QWidget& shown, const GuiScaleAnswer& answer)
{
    auto* const dialog = qobject_cast<ScaleDialog*>(&shown);
    if (dialog == nullptr)
    {
        fail("another dialog than the scale dialog opened: " + shortClassName(shown));
        rejectDialog(shown);
        return;
    }
    GuiQuestion question;
    question.kind        = GuiQuestionKind::SCALE;
    question.title       = utf8(dialog->windowTitle());
    question.scaleShown  = scaleState(*dialog);
    const std::size_t at = stepQuestions().size();
    stepQuestions().push_back(std::move(question));
    std::string problem               = scaleEdits(*dialog, answer);
    stepQuestions()[at].scaleAnswered = scaleState(*dialog);
    if (problem.empty())
    {
        if (answer.button == "scale")
        {
            problem = click(dialog->scaleButton(), "Scale");
        }
        else if (answer.button == "cancel")
        {
            problem = click(dialog->cancelButton(), "Cancel");
        }
        else
        {
            problem = "the scale dialog's buttons are scale and cancel";
        }
    }
    fail(problem);
    if (dialog->isVisible())
    {
        fail(leftOpen(answer.button, *dialog));
        dialog->reject();
    }
}

std::string DesignTabScenario::scaleEdits(ScaleDialog& dialog, const GuiScaleAnswer& answer)
{
    if (answer.scope.has_value())
    {
        const QComboBox& scopes = dialog.selectionOption();
        int              index  = -1;
        for (int item = 0; item < scopes.count(); ++item)
        {
            if (scaleScopeId(static_cast<ScaleScope>(scopes.itemData(item).toInt())) ==
                *answer.scope)
            {
                index = item;
            }
        }
        if (index < 0)
        {
            return std::format("the scale dialog offers no scope {}", *answer.scope);
        }
        if (std::string problem =
                chooseComboItem(dialog.selectionOption(), index, "selectionOption");
            !problem.empty())
        {
            return problem;
        }
    }
    const std::array<std::pair<const std::optional<GuiTypedValue>*, std::string_view>, 3> numbers{
        std::pair{&answer.multiplier, std::string_view("multiplierSpinner")},
        std::pair{&answer.from, std::string_view("fromSpinner")},
        std::pair{&answer.to, std::string_view("toSpinner")}};
    for (const auto& [value, name] : numbers)
    {
        if (!value->has_value())
        {
            continue;
        }
        UnitSpinBox*  spinBox = &dialog.multiplierSpinner();
        UnitSelector* unit    = &dialog.multiplierUnit();
        if (name == "fromSpinner")
        {
            spinBox = &dialog.fromSpinner();
            unit    = &dialog.fromUnit();
        }
        else if (name == "toSpinner")
        {
            spinBox = &dialog.toSpinner();
            unit    = &dialog.toUnit();
        }
        if (std::string problem = typeValue(*spinBox, unit, (*value)->unit, (*value)->text, name);
            !problem.empty())
        {
            return problem;
        }
    }
    if (answer.scaleMass.has_value())
    {
        if (std::string problem =
                setChecked(dialog.scaleMassValues(), *answer.scaleMass, "scaleMassValues");
            !problem.empty())
        {
            return problem;
        }
    }
    if (answer.scaleOffsets.has_value())
    {
        return setChecked(dialog.scaleOffsets(), *answer.scaleOffsets, "scaleOffsets");
    }
    return {};
}

void DesignTabScenario::answerCustomMaterial(QWidget& shown, const GuiCustomMaterialAnswer& answer)
{
    auto* const dialog = qobject_cast<CustomMaterialDialog*>(&shown);
    if (dialog == nullptr)
    {
        fail("another dialog than the custom material dialog opened: " + shortClassName(shown));
        rejectDialog(shown);
        return;
    }
    GuiQuestion question;
    question.kind  = GuiQuestionKind::CUSTOM_MATERIAL;
    question.title = utf8(dialog->windowTitle());
    if (const QLabel* const heading = dialog->headingLabel(); heading != nullptr)
    {
        question.headings.push_back(utf8(heading->text()));
    }
    question.materialShown = customMaterialState(*dialog);
    const std::size_t at   = stepQuestions().size();
    stepQuestions().push_back(std::move(question));
    std::string problem                  = customMaterialEdits(*dialog, answer);
    stepQuestions()[at].materialAnswered = customMaterialState(*dialog);
    if (problem.empty())
    {
        if (answer.button == "ok")
        {
            problem = click(dialog->okButton(), "OK");
        }
        else if (answer.button == "cancel")
        {
            problem = click(dialog->cancelButton(), "Cancel");
        }
        else
        {
            problem = "the custom material dialog's buttons are ok and cancel";
        }
    }
    fail(problem);
    if (dialog->isVisible())
    {
        fail(leftOpen(answer.button, *dialog));
        dialog->reject();
    }
}

std::string DesignTabScenario::customMaterialEdits(CustomMaterialDialog&          dialog,
                                                   const GuiCustomMaterialAnswer& answer)
{
    std::string problem;
    if (answer.name.has_value())
    {
        problem = typeText(dialog.nameField(), "nameField", *answer.name);
    }
    if (problem.empty() && answer.type.has_value())
    {
        problem = chooseMaterialType(dialog, *answer.type);
    }
    if (problem.empty() && answer.density.has_value())
    {
        problem = typeValue(dialog.densitySpinner(), &dialog.densityUnit(), answer.density->unit,
                            answer.density->text, "densitySpinner");
    }
    if (problem.empty() && answer.shearModulus.has_value())
    {
        problem =
            typeValue(dialog.shearModulusSpinner(), &dialog.shearModulusUnit(),
                      answer.shearModulus->unit, answer.shearModulus->text, "shearModulusSpinner");
    }
    if (problem.empty() && answer.group.has_value())
    {
        problem = chooseMaterialGroup(dialog, *answer.group);
    }
    if (problem.empty() && answer.addToDatabase.has_value())
    {
        QCheckBox* const add = dialog.addBox();
        problem = add == nullptr ? "the custom material dialog has no box Add material to database"
                                 : setChecked(*add, *answer.addToDatabase, "addBox");
    }
    return problem;
}

void DesignTabScenario::answerDisplaySettings(QWidget&                        shown,
                                              const GuiDisplaySettingsAnswer& answer)
{
    auto* const dialog = qobject_cast<DisplaySettingsDialog*>(&shown);
    if (dialog == nullptr)
    {
        fail("View settings opened another dialog than the display settings: " +
             shortClassName(shown));
        rejectDialog(shown);
        return;
    }
    const QPointer<DisplaySettingsDialog> alive(dialog);
    GuiQuestion                           question;
    question.kind         = GuiQuestionKind::DISPLAY_SETTINGS;
    question.title        = utf8(dialog->windowTitle());
    question.displayShown = displaySettingsState(*dialog);
    const std::size_t at  = stepQuestions().size();
    stepQuestions().push_back(std::move(question));
    std::string problem;
    for (std::size_t edit = 0; edit < answer.edits.size() && problem.empty(); ++edit)
    {
        if (problem = displayEdit(*dialog, answer.edits[edit]); !problem.empty())
        {
            problem = std::format("edit {} of the display settings: {}", edit, problem);
        }
        settle();
        if (alive.isNull())
        {
            fail("the display settings dialog went during its edits");
            return;
        }
    }
    stepQuestions()[at].displayAnswered = displaySettingsState(*dialog);
    if (problem.empty())
    {
        if (answer.button == "ok")
        {
            problem = click(dialog->okButton(), "OK");
        }
        else if (answer.button == "cancel")
        {
            problem = click(dialog->cancelButton(), "Cancel");
        }
        else
        {
            problem = "the display settings' buttons are ok and cancel";
        }
    }
    fail(problem);
    if (!alive.isNull() && dialog->isVisible())
    {
        fail(leftOpen(answer.button, *dialog));
        dialog->reject();
    }
}

std::string DesignTabScenario::displayEdit(DisplaySettingsDialog& dialog,
                                           const GuiDisplayEdit&  edit)
{
    using Item = DesignViewColors::Item;
    switch (edit.kind)
    {
        case GuiDisplayEditKind::COLOR:
        {
            if (edit.field != "color2DButton" && edit.field != "textColor2DButton")
            {
                return std::format("the display settings have no colour button {}", edit.field);
            }
            const Item item = edit.field == "color2DButton" ? Item::BACKGROUND_2D : Item::TEXT_2D;
            return chooseColor(dialog.colorButton(item), edit.color, edit.field);
        }
        case GuiDisplayEditKind::RESET:
        {
            if (edit.field != "reset2DBgButton" && edit.field != "reset2DTextButton")
            {
                return std::format("the display settings have no reset button {}", edit.field);
            }
            const Item item = edit.field == "reset2DBgButton" ? Item::BACKGROUND_2D : Item::TEXT_2D;
            return click(dialog.resetButton(item), edit.field);
        }
        case GuiDisplayEditKind::SAVE_AS_DEFAULT:
        {
            queueConfirm("the answer to Save as Default", edit.confirm);
            if (edit.message.has_value())
            {
                queueConfirm("the answer to Save as Default's message", *edit.message);
            }
            QPushButton& button = dialog.saveAsDefaultButton();
            return withAnswers([&button] { return click(button, "Save as Default"); });
        }
        case GuiDisplayEditKind::ITEM:
        case GuiDisplayEditKind::CHECK:
            // The 3D controls of a scenario of version 5 (parseGuiScenario() refuses them in one
            // of version 4).
            return std::format(
                "the display settings' 3D control {} is no edit of the Design "
                "tab's scenario",
                edit.field);
    }
    QTROCKET_UNREACHABLE();
}

void DesignTabScenario::answerDecalSelection(QWidget& shown, const GuiExportDecalsAnswer& answer)
{
    auto* const dialog = qobject_cast<ExportDecalSelectionDialog*>(&shown);
    if (dialog == nullptr)
    {
        fail("another dialog than the decal selection opened: " + shortClassName(shown));
        rejectDialog(shown);
        return;
    }
    const QListWidget&             list     = dialog->decalList();
    const OpenRocketDocument&      document = scenarioWindow().document();
    std::string                    problem;
    const std::vector<std::string> names = listedDecalNames(list, document, problem);
    GuiQuestion                    question;
    question.kind           = GuiQuestionKind::EXPORT_DECALS;
    question.title          = utf8(dialog->windowTitle());
    question.decals         = names;
    question.decalsSelected = tickedDecals(list, names);
    const std::size_t at    = stepQuestions().size();
    stepQuestions().push_back(std::move(question));
    if (problem.empty() && names.size() != document.getDecalList().size())
    {
        problem = "the decal selection does not list the design's decal images";
    }
    if (problem.empty() && answer.decals.has_value())
    {
        bool changed = false;
        for (int row = 0; row < list.count(); ++row)
        {
            const bool wanted =
                std::ranges::find(*answer.decals, names[static_cast<std::size_t>(row)]) !=
                answer.decals->end();
            if ((list.item(row)->checkState() == Qt::Checked) != wanted)
            {
                // A click on the row's check box, as a user ticks or unticks it.
                QTest::mouseClick(list.viewport(), Qt::LeftButton, Qt::NoModifier,
                                  checkIndicatorCenter(list, row));
                settle();
                changed = true;
            }
        }
        if (!changed)
        {
            problem = "the decal selection ticks those decals already";
        }
        else if (tickedDecals(list, names) != *answer.decals)
        {
            problem = "the decal selection does not tick the answer's decals after the clicks";
        }
    }
    stepQuestions()[at].decalsAnswered = tickedDecals(list, names);
    if (problem.empty())
    {
        if (answer.button == "ok")
        {
            problem = click(dialog->okButton(), "OK");
        }
        else if (answer.button == "cancel")
        {
            problem = click(dialog->cancelButton(), "Cancel");
        }
        else
        {
            problem = "the decal selection's buttons are ok and cancel";
        }
    }
    fail(problem);
    if (dialog->isVisible())
    {
        fail(leftOpen(answer.button, *dialog));
        dialog->reject();
    }
}

void DesignTabScenario::queueConfirm(std::string name, const GuiConfirmAnswer& answer)
{
    m_designPrompts->queueDesignAnswer(
        std::move(name), [this, answer](QWidget& dialog) { answerConfirm(dialog, answer); });
}

void DesignTabScenario::answerConfirm(QWidget& shown, const GuiConfirmAnswer& answer)
{
    GuiQuestion             question;
    QList<QAbstractButton*> buttons;
    if (const auto* const option = qobject_cast<const OptionDialog*>(&shown); option != nullptr)
    {
        question = confirmQuestion(*option);
        buttons  = option->buttonBox()->buttons();
    }
    else if (const auto* const message = qobject_cast<const DetailDialog*>(&shown);
             message != nullptr)
    {
        question.kind  = GuiQuestionKind::CONFIRM;
        question.title = utf8(message->windowTitle());
        for (const QString& line : message->messageLines())
        {
            question.message.push_back(utf8(line));
        }
        buttons = message->buttonBox()->buttons();
        for (const QAbstractButton* const button : buttons)
        {
            question.buttons.push_back(shownText(button->text()));
        }
    }
    else
    {
        fail("a question or message is no OptionDialog or DetailDialog: " + shortClassName(shown));
        rejectDialog(shown);
        return;
    }
    stepQuestions().push_back(std::move(question));
    QAbstractButton*       chosen = nullptr;
    const std::string_view text   = confirmButtonText(answer.button);
    for (QAbstractButton* const button : buttons)
    {
        if (!text.empty() && shownText(button->text()) == text)
        {
            chosen = button;
        }
    }
    const std::string problem = chosen == nullptr ? "the question has no button " + answer.button
                                                  : click(*chosen, answer.button);
    fail(problem);
    if (shown.isVisible())
    {
        fail(leftOpen(answer.button, shown));
        rejectDialog(shown);
    }
}

// -------------------------------------------------------------- the colour and file choosers

void DesignTabScenario::colorAsked(const QColor& initial, const QString& title,
                                   const std::optional<QColor>& answer)
{
    GuiQuestion question;
    question.kind          = GuiQuestionKind::COLOR;
    question.title         = utf8(title);
    question.colorShown    = rgba(initial);
    question.colorAnswered = rgba(answer.value_or(initial));
    stepQuestions().push_back(std::move(question));
}

void DesignTabScenario::openFileAsked(const UserPrompts::OpenFileRequest& request)
{
    GuiQuestion question;
    question.title = utf8(request.title);
    if (request.selection == UserPrompts::OpenFileSelection::DIRECTORY && m_saveChooser.has_value())
    {
        // Save decal images' directory, below the export directory.
        const QtRocket::Test::GuiSaveChooserAnswer answer = *m_saveChooser;
        m_saveChooser.reset();
        question.kind     = GuiQuestionKind::SAVE_FILE;
        question.saveMode = "directory";
        if (answer.button == "open" && !answer.directory.empty())
        {
            const std::filesystem::path directory =
                answer.directory == "." ? m_exportDirectory
                                        : m_exportDirectory / pathFromUtf8(answer.directory);
            question.directory = answer.directory;
            prompts().answerOpenFiles(
                UserPrompts::OpenFileAnswer{.files = {directory}, .directory = directory});
        }
        else
        {
            fail(answer.button == "cancel"
                     ? std::string()
                     : "a directory chooser's answer is open with a directory, "
                       "or cancel");
            prompts().answerOpenFiles(std::nullopt);
        }
        stepQuestions().push_back(std::move(question));
        return;
    }
    question.kind = GuiQuestionKind::OPEN_FILE;
    if (!m_textureFile.has_value())
    {
        // The script answers it: no answer is scripted, a test failure.
        ++m_unanswered;
        stepQuestions().push_back(std::move(question));
        return;
    }
    const GuiFileAnswer answer = *m_textureFile;
    m_textureFile.reset();
    if (answer.button == "open")
    {
        const Result<std::filesystem::path> file = QtRocket::Test::guiRepositoryFile(answer.file);
        if (!file)
        {
            fail(file.error().message);
            prompts().answerOpenFiles(std::nullopt);
        }
        else
        {
            question.file = answer.file;
            prompts().answerOpenFiles(
                UserPrompts::OpenFileAnswer{.files = {*file}, .directory = file->parent_path()});
        }
    }
    else
    {
        prompts().answerOpenFiles(std::nullopt);
    }
    stepQuestions().push_back(std::move(question));
}

void DesignTabScenario::saveFileAsked(const UserPrompts::SaveFileRequest& request)
{
    GuiQuestion question;
    question.kind     = GuiQuestionKind::SAVE_FILE;
    question.title    = utf8(request.title);
    question.saveMode = "file";
    if (!request.fileName.isEmpty())
    {
        question.proposed = utf8(request.fileName);
    }
    if (!m_saveChooser.has_value())
    {
        // The script answers it: no answer is scripted, a test failure.
        ++m_unanswered;
        stepQuestions().push_back(std::move(question));
        return;
    }
    const QtRocket::Test::GuiSaveChooserAnswer answer = *m_saveChooser;
    m_saveChooser.reset();
    if (answer.button == "save" && !answer.file.empty())
    {
        question.file = answer.file;
        prompts().answerSaveFile(
            UserPrompts::SaveFileAnswer{.file      = m_exportDirectory / pathFromUtf8(answer.file),
                                        .directory = m_exportDirectory,
                                        .saveSimulationData = std::nullopt});
    }
    else
    {
        fail(answer.button == "cancel" ? std::string()
                                       : "a save chooser's answer is save with a file, or cancel");
        prompts().answerSaveFile(std::nullopt);
    }
    stepQuestions().push_back(std::move(question));
}

}  // namespace QtRocket::Gui::Test

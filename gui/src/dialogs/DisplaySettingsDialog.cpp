#include "QtRocket/gui/dialogs/DisplaySettingsDialog.h"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string_view>
#include <type_traits>
#include <variant>

#include <QColor>
#include <QDialog>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QPointer>
#include <QPushButton>
#include <QString>
#include <QStringList>
#include <QTabWidget>
#include <QVBoxLayout>
#include <QWidget>
#include <Qt>
#include <QtContainerFwd>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/events/DocumentChangeEvent.h"
#include "QtRocket/gui/dialogs/ModalDialog.h"
#include "QtRocket/gui/figure/DesignViewColors.h"
#include "QtRocket/gui/figure/RocketPanel.h"
#include "QtRocket/gui/util/ColorConversion.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/Icons.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/ColorChooserButton.h"
#include "QtRocket/preferences/DocumentPreferences.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

namespace
{

using Item = DesignViewColors::Item;

/// The index of @p item in the rows and the originals: its place in kColorItems (an item without
/// a row is a BugError).
[[nodiscard]] std::size_t indexOf(Item item)
{
    // By index: an iterator of std::array is a pointer here and a class under MSVC.
    for (std::size_t index = 0; index < DisplaySettingsDialog::kColorItems.size(); ++index)
    {
        if (DisplaySettingsDialog::kColorItems.at(index) == item)
        {
            return index;
        }
    }
    bug("the display settings have no row for this colour");
}

/// Whether @p first and @p second are the same colour without their alpha (as the preferences
/// store a colour: "R,G,B").
[[nodiscard]] bool sameOpaqueColor(const QColor& first, const QColor& second) noexcept
{
    return first.rgb() == second.rgb();
}

/// The theme's colour of @p item: UITheme.getColor(UITheme.Keys.BACKGROUND or TEXT), the factory
/// default.
[[nodiscard]] QColor themeColorOf(Item item)
{
    return DesignViewColors::themeColor(item, QGuiApplication::palette());
}

/// The stored value @p value under @p key of @p preferences again, or no value under it for
/// nullopt.
void restoreStoredValue(DocumentPreferences& preferences, std::string_view key,
                        const std::optional<DocumentPreferences::Value>& value)
{
    if (!value.has_value())
    {
        preferences.removePreference(key);
        return;
    }
    std::visit(
        [&preferences, key](const auto& stored) {
            using Stored = std::decay_t<decltype(stored)>;
            if constexpr (std::is_same_v<Stored, bool>)
            {
                preferences.putBoolean(key, stored);
            }
            else if constexpr (std::is_same_v<Stored, int>)
            {
                preferences.putInt(key, stored);
            }
            else if constexpr (std::is_same_v<Stored, double>)
            {
                preferences.putDouble(key, stored);
            }
            else
            {
                preferences.putString(key, stored);
            }
        },
        *value);
}

/// The preferences of @p preferences but the colours the dialog sets and Cancel puts back
/// (DisplaySettingsDialog::kColorItems' keys).
[[nodiscard]] DocumentPreferences::Map otherPreferencesOf(const DocumentPreferences& preferences)
{
    DocumentPreferences::Map others = preferences.preferences();
    for (const Item item : DisplaySettingsDialog::kColorItems)
    {
        const auto found = others.find(DesignViewColors::documentKey(item));
        if (found != others.end())
        {
            others.erase(found);
        }
    }
    return others;
}

/// The texts of @p item's row: its label and its tooltip.
struct RowTexts
{
    QString label;
    QString toolTip;
};

[[nodiscard]] RowTexts rowTexts(Item item)
{
    switch (item)
    {
        case Item::BACKGROUND_2D:
            return {//: RocketPanel.dlg.displaySettings.2DBackground
                    .label = DisplaySettingsDialog::tr("2D View Background:"),
                    //: RocketPanel.dlg.displaySettings.2DBackground.ttip
                    .toolTip = DisplaySettingsDialog::tr(
                        "Set the background color used in the 2D design view.")};
        case Item::TEXT_2D:
            return {//: RocketPanel.dlg.displaySettings.2DTextColor
                    .label = DisplaySettingsDialog::tr("2D View Text Color:"),
                    //: RocketPanel.dlg.displaySettings.2DTextColor.ttip
                    .toolTip = DisplaySettingsDialog::tr(
                        "Set the text and measurement color used in the 2D design view.")};
        case Item::BACKGROUND_3D:
        case Item::TEXT_3D:
            // No row yet: the 3D rows are Milestone 6's (not in kColorItems).
            break;
    }
    QTROCKET_UNREACHABLE();
}

/// The object names of @p item's row, Java's fields and locals: the label, the colour button and
/// the reset button.
struct RowNames
{
    QString label;
    QString color;
    QString reset;
};

[[nodiscard]] RowNames rowNames(Item item)
{
    switch (item)
    {
        case Item::BACKGROUND_2D:
            return {.label = QStringLiteral("label2D"),
                    .color = QStringLiteral("color2DButton"),
                    .reset = QStringLiteral("reset2DBgButton")};
        case Item::TEXT_2D:
            return {.label = QStringLiteral("label2DText"),
                    .color = QStringLiteral("textColor2DButton"),
                    .reset = QStringLiteral("reset2DTextButton")};
        case Item::BACKGROUND_3D:
        case Item::TEXT_3D:
            // No row yet: the 3D rows are Milestone 6's (not in kColorItems).
            break;
    }
    QTROCKET_UNREACHABLE();
}

/// A button of the dialog that Return does not press (only OK, the default button, takes it).
void makeNoAutoDefault(QPushButton& button)
{
    button.setAutoDefault(false);
    button.setDefault(false);
}

}  // namespace

DisplaySettingsDialog::DisplaySettingsDialog(RocketPanel& panel, const GuiServices& services,
                                             QWidget* parent)
  : QDialog(parent),
    m_services(services),
    m_document(&panel.document()),
    m_panel(&panel),
    m_originallySaved(panel.document().isSaved()),
    m_tabs(makeChild<QTabWidget>(this)),
    m_generalPanel(makeChild<QWidget>(this))
{
    setObjectName(QStringLiteral("displaySettingsDialog"));
    //: RocketPanel.dlg.displaySettings.title
    setWindowTitle(tr("Design View Display Settings"));
    // Dialog.ModalityType.APPLICATION_MODAL.
    setWindowModality(Qt::ApplicationModal);

    // The colours as stored now (docPreferences.getColor(..., null)): what Cancel puts back.
    for (const Item item : kColorItems)
    {
        const DocumentPreferences::DocumentPreference* const stored =
            documentPreferences().find(DesignViewColors::documentKey(item));
        if (stored != nullptr)
        {
            m_originals.at(indexOf(item)) = stored->value();
        }
    }
    // What Cancel does not put back (a lost change found while porting, below).
    m_otherPreferences = otherPreferencesOf(documentPreferences());
    // A change found while porting that OpenRocket loses: a change from outside the dialog while
    // it is open (the decal file watcher polls on during its event loop: a decal image saved in
    // its editor changes the components that show it) leaves the design unsaved after a Cancel.
    m_documentChanges = m_document->documentChanged().connect(
        [this](const DocumentChangeEvent& event) { documentChanged(event); });

    // MigLayout("fill, ins 15", "[grow]", "[grow][]"): the tabs take the room ("grow, wrap").
    auto* layout = makeChild<QVBoxLayout>(this);
    layout->setContentsMargins(kInsets, kInsets, kInsets, kInsets);
    layout->setSpacing(kRelatedGap);
    m_tabs->setObjectName(QStringLiteral("tabbedPane"));
    layout->addWidget(m_tabs, 1);

    // The General tab, MigLayout("fill, ins 10", "[][grow][]"): label, colour button ("growx"),
    // reset button; a row each ("wrap", the last "wrap para").
    m_generalPanel->setObjectName(QStringLiteral("generalPanel"));
    auto* grid = makeChild<QGridLayout>(m_generalPanel);
    grid->setContentsMargins(kTabInsets, kTabInsets, kTabInsets, kTabInsets);
    grid->setHorizontalSpacing(kRelatedGap);
    grid->setVerticalSpacing(kRelatedGap);
    grid->setColumnStretch(1, 1);
    int gridRow = 0;
    for (const Item item : kColorItems)
    {
        makeRow(*grid, item, gridRow);
        ++gridRow;
    }
    // The 3D rows and the "3D Rendering" box below them are Milestone 6's; the rows keep to the
    // top ("fill" without a growing row).
    grid->setRowStretch(gridRow, 1);
    //: RocketPanel.dlg.displaySettings.generalTab
    m_tabs->addTab(m_generalPanel, tr("General"));
    // The "Advanced" tab (the 3D view's settings) is Milestone 6's.

    // The buttons' row: "split 3, right", OK and Cancel each "gap para".
    auto* buttonPanel = makeChild<QWidget>(this);
    buttonPanel->setObjectName(QStringLiteral("buttonPanel"));
    auto* buttons = makeChild<QHBoxLayout>(buttonPanel);
    buttons->setContentsMargins(0, 0, 0, 0);
    buttons->setSpacing(0);
    buttons->addStretch(1);
    //: RocketPanel.btn.saveAsDefault
    m_saveAsDefault = makeChild<QPushButton>(buttonPanel, tr("Save as Default"));
    m_saveAsDefault->setObjectName(QStringLiteral("saveAsDefaultButton"));
    //: RocketPanel.btn.saveAsDefault.ttip
    m_saveAsDefault->setToolTip(tr("Save current settings as default for new designs"));
    makeNoAutoDefault(*m_saveAsDefault);
    buttons->addWidget(m_saveAsDefault);
    buttons->addSpacing(kParagraphGap);
    //: button.ok
    m_ok = makeChild<QPushButton>(buttonPanel, tr("OK"));
    m_ok->setObjectName(QStringLiteral("okButton"));
    makeNoAutoDefault(*m_ok);
    // GUIUtil.setDisposableDialogOptions(this, okButton): OK is the default button.
    m_ok->setDefault(true);
    buttons->addWidget(m_ok);
    buttons->addSpacing(kParagraphGap);
    //: button.cancel
    m_cancel = makeChild<QPushButton>(buttonPanel, tr("Cancel"));
    m_cancel->setObjectName(QStringLiteral("cancelButton"));
    makeNoAutoDefault(*m_cancel);
    buttons->addWidget(m_cancel);
    layout->addWidget(buttonPanel);

    connect(m_saveAsDefault, &QPushButton::clicked, this,
            guarded([this] { handleSaveAsDefault(); }, QStringLiteral("saveAsDefaultButton")));
    connect(m_ok, &QPushButton::clicked, this,
            guarded([this] { ok(); }, QStringLiteral("okButton")));
    connect(m_cancel, &QPushButton::clicked, this,
            guarded([this] { cancel(); }, QStringLiteral("cancelButton")));
}

DisplaySettingsDialog::~DisplaySettingsDialog() = default;

void DisplaySettingsDialog::showDialog(QWidget* parent, RocketPanel& panel,
                                       const GuiServices& services)
{
    // new DisplaySettingsDialog(windowAncestor, this).setVisible(true), made for the call so that
    // the window closed while it is open takes it along.
    const QPointer<RocketPanel> alive(&panel);
    {
        ModalDialog<DisplaySettingsDialog> dialog(parent, panel, services);
        dialog.exec();
    }
    // Then updateBackgroundColors(), updateTextColors() and updateFigures().
    if (RocketPanel* const shown = alive.data(); shown != nullptr)
    {
        shown->updateBackgroundColors();
        shown->updateTextColors();
        shown->updateFigures();
    }
}

QLabel& DisplaySettingsDialog::label(DesignViewColors::Item item) const
{
    return *row(item).label;
}

ColorChooserButton& DisplaySettingsDialog::colorButton(DesignViewColors::Item item) const
{
    return *row(item).color;
}

QPushButton& DisplaySettingsDialog::resetButton(DesignViewColors::Item item) const
{
    return *row(item).reset;
}

QColor DisplaySettingsDialog::colorWithoutDocumentColor(DesignViewColors::Item item) const
{
    // getEffectiveColor(null, the application's default, the theme's).
    return DesignViewColors::applicationDefault(m_services.preferences(), item)
        .value_or(themeColorOf(item));
}

bool DisplaySettingsDialog::areSettingsAtDefault() const
{
    return std::ranges::all_of(kColorItems, [this](Item item) {
        return sameOpaqueColor(row(item).color->selectedColor(), colorWithoutDocumentColor(item));
    });
}

void DisplaySettingsDialog::colorChosen(DesignViewColors::Item item, const QColor& color)
{
    // saveColorIfDifferent(), with OpenRocket bug 92 fixed: Java stored the colour unless it was
    // the theme's, so with an application default the theme's own colour stored nothing and the
    // view showed the application's default instead of the colour chosen. Here the document
    // keeps its colour unless it is the one the view shows without it.
    DocumentPreferences&   preferences = documentPreferences();
    const std::string_view key         = DesignViewColors::documentKey(item);
    if (sameOpaqueColor(color, colorWithoutDocumentColor(item)))
    {
        preferences.putColor(key, std::nullopt);
    }
    else
    {
        preferences.putColor(key, ColorConversion::fromQColor(color));
    }
    updateResetButton(item);
    m_defaultStateClicks = 0;
    updateView();
}

void DisplaySettingsDialog::resetColor(DesignViewColors::Item item)
{
    // OpenRocket bug 91: Java's reset showed the theme's colour (forceUpdateView()) while the
    // view, once the dialog had closed, showed the application's default. Here the reset removes
    // the document's colour, and the button and the view show the colour without one at once.
    documentPreferences().putColor(DesignViewColors::documentKey(item), std::nullopt);
    row(item).color->setSelectedColor(colorWithoutDocumentColor(item));
    updateResetButton(item);
    m_defaultStateClicks = 0;
    updateView();
}

void DisplaySettingsDialog::handleSaveAsDefault()
{
    UserPrompts& prompts = m_services.prompts();
    // Check if settings are already at defaults (easter egg).
    if (areSettingsAtDefault())
    {
        ++m_defaultStateClicks;
        const QString text =
            m_defaultStateClicks >= kFunnyClickCount
                //: RocketPanel.dlg.saveAsDefault.alreadyDefault.funny
                ? tr("Your settings are already at default. Are you testing if something will "
                     "happen if you keep pressing this button? Well, it worked!")
                //: RocketPanel.dlg.saveAsDefault.alreadyDefault.message
                : tr("Your current settings are already at their default values.");
        prompts.showMessage(this, {.severity = UserPrompts::Severity::INFORMATION,
                                   //: RocketPanel.dlg.saveAsDefault.alreadyDefault.title
                                   .title = tr("Already Using Defaults"),
                                   .lines = QStringList{text}});
        return;
    }

    const QPointer<DisplaySettingsDialog> self(this);
    const bool                            yes = prompts.askYesNo(
        this, {.severity = UserPrompts::Severity::QUESTION,
               //: RocketPanel.dlg.saveAsDefault.confirm.title
               .title = tr("Save as Default"),
               //: RocketPanel.dlg.saveAsDefault.confirm.message
               .text = tr("Save the current display settings as default for all new designs?")});
    if (self.isNull() || !yes)
    {
        return;
    }
    saveAsDefaults();
    prompts.showMessage(
        this,
        {.severity = UserPrompts::Severity::INFORMATION,
         //: RocketPanel.dlg.saveAsDefault.success.title
         .title = tr("Settings Saved"),
         //: RocketPanel.dlg.saveAsDefault.success.message
         .lines = QStringList{tr("Display settings have been saved as default for new designs.")}});
}

void DisplaySettingsDialog::ok()
{
    // dispose(): the live changes stay.
    accept();
}

void DisplaySettingsDialog::cancel()
{
    if (m_cancelling)
    {
        return;
    }
    m_cancelling = true;
    // Revert live-preview changes before closing. A clean document must remain clean.
    DocumentPreferences& preferences = documentPreferences();
    for (const Item item : kColorItems)
    {
        restoreStoredValue(preferences, DesignViewColors::documentKey(item),
                           m_originals.at(indexOf(item)));
    }
    updateView();
    // Only when nothing but the preview's writes changed the design (isOriginallySaved()).
    if (isOriginallySaved())
    {
        // No document event tells of it: the window renews its title after the dialog
        // (OpenRocket bug 93, WindowManager).
        m_document->setSaved(true);
    }
    QDialog::reject();
}

void DisplaySettingsDialog::reject()
{
    // DO_NOTHING_ON_CLOSE + windowClosing() and Escape (WINDOW_CLOSING): cancelAndDispose(). Qt
    // calls it from the dialog's key and close events, so what the core throws is reported here,
    // as the Cancel button's connection reports it.
    Guard::run([this] { cancel(); }, QStringLiteral("cancelButton"));
}

void DisplaySettingsDialog::makeRow(QGridLayout& grid, DesignViewColors::Item item, int gridRow)
{
    const RowTexts texts = rowTexts(item);
    const RowNames names = rowNames(item);
    Row&           made  = m_rows.at(indexOf(item));

    made.label = makeChild<QLabel>(m_generalPanel, texts.label);
    made.label->setObjectName(names.label);
    made.label->setToolTip(texts.toolTip);
    // "gapright unrel": the unrelated gap after the label, the grid's related gap included.
    made.label->setContentsMargins(0, 0, kUnrelatedGap - kRelatedGap, 0);
    grid.addWidget(made.label, gridRow, 0);

    // getEffectiveColor(): the document's, else the application's default, else the theme's.
    made.color = makeChild<ColorChooserButton>(
        m_generalPanel,
        DesignViewColors::shownColor(documentPreferences(), m_services.preferences(), item,
                                     QGuiApplication::palette()),
        m_services.prompts());
    made.color->setObjectName(names.color);
    made.color->setToolTip(texts.toolTip);
    makeNoAutoDefault(*made.color);
    grid.addWidget(made.color, gridRow, 1);

    made.reset = makeChild<QPushButton>(m_generalPanel);
    made.reset->setObjectName(names.reset);
    made.reset->setIcon(Icons::icon(Icons::Id::RESET));
    //: RocketPanel.btn.reset.ttip
    made.reset->setToolTip(tr("Reset to factory default"));
    makeNoAutoDefault(*made.reset);
    grid.addWidget(made.reset, gridRow, 2);
    updateResetButton(item);

    connect(made.color, &ColorChooserButton::colorChosen, this,
            guarded([this, item](const QColor& color) { colorChosen(item, color); }, names.color));
    connect(made.reset, &QPushButton::clicked, this,
            guarded([this, item] { resetColor(item); }, names.reset));
}

const DisplaySettingsDialog::Row& DisplaySettingsDialog::row(DesignViewColors::Item item) const
{
    return m_rows.at(indexOf(item));
}

void DisplaySettingsDialog::updateResetButton(DesignViewColors::Item item)
{
    // updateResetButtonState(), with OpenRocket bug 91 fixed: enabled while the document has a
    // colour of its own, which the reset removes (Java: while the colour is not the theme's).
    row(item).reset->setEnabled(
        DesignViewColors::documentColor(documentPreferences(), item).has_value());
}

void DisplaySettingsDialog::updateView()
{
    // update2DView() and updateTextColors(): the panel's colours as the document's preferences
    // and the defaults give them, and its repaint.
    if (RocketPanel* const panel = m_panel.data(); panel != nullptr)
    {
        panel->updateBackgroundColors();
        panel->updateTextColors();
    }
}

void DisplaySettingsDialog::saveAsDefaults()
{
    // Get current effective colors from buttons (which show the effective color); only save if
    // different from theme defaults.
    Preferences& preferences = m_services.preferences();
    for (const Item item : kColorItems)
    {
        const QColor           current = row(item).color->selectedColor();
        const std::string_view key     = DesignViewColors::applicationDefaultKey(item);
        if (!sameOpaqueColor(current, themeColorOf(item)))
        {
            preferences.putColor(key, ColorConversion::fromQColor(current));
        }
        else
        {
            preferences.putString(key, std::nullopt);
        }
    }
}

DocumentPreferences& DisplaySettingsDialog::documentPreferences() const
{
    return m_document->getDocumentPreferences();
}

bool DisplaySettingsDialog::isOriginallySaved() const
{
    // The preview's writes change the colours alone, which Cancel puts back (Java's test of the
    // dialog writes a colour there itself); a change of any other preference stays after a Cancel
    // and keeps the design unsaved.
    return m_originallySaved && otherPreferencesOf(documentPreferences()) == m_otherPreferences;
}

void DisplaySettingsDialog::documentChanged(const DocumentChangeEvent& event)
{
    // A change of a component (a decal image's change is one of each component that shows it) or
    // of a simulation stays after a Cancel: OpenRocket's originalDocumentWasSaved ignored it, a
    // lost change (class comment). The document's preferences are compared when Cancel asks
    // (isOriginallySaved()); an event of the document itself changes nothing of the design (an
    // unused decal image removed) or comes with the components' events (undo, redo, a used decal
    // image removed).
    if (event.getComponent() != nullptr || event.getSimulation() != nullptr)
    {
        m_originallySaved = false;
    }
}

}  // namespace QtRocket::Gui

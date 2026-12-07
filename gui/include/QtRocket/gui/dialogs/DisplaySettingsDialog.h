#pragma once

#include <array>
#include <optional>

#include <QColor>
#include <QDialog>
#include <QObject>
#include <QPointer>

#include "QtRocket/document/events/DocumentChangeEvent.h"
#include "QtRocket/gui/figure/DesignViewColors.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/preferences/DocumentPreferences.h"
#include "QtRocket/util/Signal.h"

class QGridLayout;
class QLabel;
class QPushButton;
class QTabWidget;
class QWidget;

namespace QtRocket
{
class OpenRocketDocument;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class ColorChooserButton;
class RocketPanel;

/// The design view's display settings, the footer's "View settings" (OpenRocket's
/// DisplaySettingsDialog, swing gui/dialogs/, its 2D part): "Design View Display Settings", modal
/// to the application, over a RocketPanel and its document, which the design window opens when
/// the panel asks for it (RocketPanel::displaySettingsRequested(): showDialog(), Java's
/// RocketPanel.showDisplaySettingsDialog()).
///
/// Layout (MigLayout "fill, ins 15", "[grow]", "[grow][]"): a tab widget ("tabbedPane") with the
/// tab "General" ("generalPanel", MigLayout "fill, ins 10", "[][grow][]"), then at the right the
/// buttons "Save as Default" ("saveAsDefaultButton", with its tooltip), "OK" ("okButton") and
/// "Cancel" ("cancelButton"), a paragraph gap apart. The General tab has a row per colour of
/// kColorItems (DesignViewColors' 2D items, in its order): "2D View Background:" ("label2D", the
/// colour button "color2DButton", the reset button "reset2DBgButton") and "2D View Text Color:"
/// ("label2DText", "textColor2DButton", "reset2DTextButton"); in each row the label and the colour
/// button share the row's tooltip, the colour button (a ColorChooserButton: "Select color" through
/// UserPrompts::askColor()) takes the row's width, and the reset button (Icons RESET, no text) has
/// the tooltip "Reset to factory default".
///
/// Each colour button starts with the colour the design view shows (DesignViewColors::shownColor():
/// the document's, else the application's default, else the theme's). A change is live: it is
/// written into the document's preferences at once (DocumentPreferences::putColor(), "R,G,B": the
/// alpha of a translucent colour is not stored, and colours are compared without it), which marks
/// the design modified, and the design view shows it (RocketPanel::updateBackgroundColors(),
/// updateTextColors(); the panel follows its document's preferences too):
/// - a colour chosen is stored as the document's own unless it is the colour the design view
///   would show without one (colorWithoutDocumentColor(): the application's default when there is
///   one, else the theme's); that colour removes the document's own (OpenRocket bug 92);
/// - the reset button removes the document's own colour, and the colour button and the view then
///   show the colour without one (OpenRocket bug 91); it is enabled while the document has a
///   colour of its own.
///
/// "Save as Default" (handleSaveAsDefault()): while each colour button shows the colour a design
/// without colours of its own would show (areSettingsAtDefault()), an INFORMATION message
/// "Already Using Defaults", "Your current settings are already at their default values.", from
/// the third click in a row on with the text "Your settings are already at default. Are you
/// testing if something will happen if you keep pressing this button? Well, it worked!" (a
/// change of a colour starts the count again); otherwise the QUESTION "Save as Default", "Save the
/// current display settings as default for all new designs?" (UserPrompts::askYesNo()), and on
/// yes each colour becomes the application's default (the preference DesignView.default2D...,
/// "R,G,B"), or the default is removed when the colour is the theme's, then the INFORMATION
/// "Settings Saved", "Display settings have been saved as default for new designs.". The design
/// view shows a new default once the dialog has closed (showDialog()).
///
/// OK (Return, the default button: every button of the dialog is no auto-default) keeps the
/// changes. Cancel, Escape and the close button put the document's colours back as they were
/// when the dialog was made, and the design view with them, and mark the design saved again when
/// it was saved then and nothing but the colours it puts back changed while the dialog was open
/// (OpenRocketDocument::setSaved(): no document event tells of it, so the window renews its title
/// after the dialog: OpenRocket bug 93, WindowManager). The preview's writes change the document's
/// colours alone, which Cancel puts back. A change of a component or a simulation while the
/// dialog is open (a decal image's file saved in its editor, which the decal file watcher tells
/// of during the dialog's event loop, changes the components that show it; the design view's
/// estimate adopts its run into a simulation), or of another preference of the document (which
/// Cancel does not put back), leaves the design unsaved after a Cancel (isOriginallySaved()).
///
/// The document must outlive the dialog; the panel may go first (then nothing more is shown).
///
/// Deviations from OpenRocket:
/// - The 3D rows ("3D View Background:", "3D View Text Color:"), the "3D Rendering" box and the
///   "Advanced" tab are Milestone 6's (they set the 3D view, which QtRocket does not have yet), so
///   "Save as Default" saves, and compares, the 2D colours alone, and Cancel puts back the 2D
///   colours alone (the dialog changes no other).
/// - OpenRocket bugs 91 and 92 (above): OpenRocket's reset showed the theme's colour until the
///   dialog closed, then the application's default, and was enabled while the colour differed
///   from the theme's; a colour chosen was stored unless it was the theme's, so the theme's own
///   colour could not be chosen over an application default.
/// - OpenRocket bug 93: after a Cancel that marked a saved design saved again, OpenRocket's title
///   kept its modified mark.
/// - A translucent colour is compared without its alpha, as it is stored (Java compares it with
///   its alpha, so a translucent copy of the theme's colour was stored as the theme's colour).
/// - The colour button takes a colour once its dialog is closed with OK (ColorChooserButton), and
///   the design view shows it then; Java's chooser shows and stores each colour picked at once.
/// - Not visible to users: Cancel puts back the stored values themselves (Java writes back the
///   colours it parsed, so a stored value that does not parse as a colour was removed, and one
///   written another way was rewritten).
/// - A change found while porting that OpenRocket loses: a change of a component or a simulation
///   of the design while the dialog is open (the decal editor's save of a decal image, through
///   the decal file watcher, which keeps polling during the dialog), or of a document preference
///   other than the colours Cancel puts back, is not marked saved by Cancel. OpenRocket marked the
///   design saved whatever changed meanwhile, so that closing the window asked nothing and the
///   edited decal was lost (DisplaySettingsDialog.java:96, 170-171).
class DisplaySettingsDialog final : public QDialog
{
    Q_OBJECT

public:
    /// The gaps of the layouts, pixels: around the dialog ("ins 15"), around the General tab's
    /// rows ("ins 10"), MigLayout's related gap (between the rows and the cells of a row), its
    /// unrelated gap (after a row's label: "gapright unrel") and its paragraph gap (between the
    /// buttons: "gap para").
    static constexpr int kInsets       = 15;
    static constexpr int kTabInsets    = 10;
    static constexpr int kRelatedGap   = 6;
    static constexpr int kUnrelatedGap = 12;
    static constexpr int kParagraphGap = 12;
    /// From how many clicks in a row of "Save as Default" at the defaults on the other text shows
    /// (defaultStateClickCount >= 3).
    static constexpr int kFunnyClickCount = 3;
    /// The colours of DesignViewColors the General tab has a row for, in their order, which the
    /// dialog stores, compares, saves as defaults and puts back: the 2D ones (the 3D rows are
    /// Milestone 6's, see the deviations). label(), colorButton() and resetButton() of another
    /// item are a BugError.
    static constexpr std::array kColorItems{DesignViewColors::Item::BACKGROUND_2D,
                                            DesignViewColors::Item::TEXT_2D};

    /// The dialog over @p panel and its document, not shown yet; @p services gives the questions
    /// and the preferences (the application's defaults). The colours shown and the document's
    /// state are read now (what Cancel puts back).
    DisplaySettingsDialog(RocketPanel& panel, const GuiServices& services,
                          QWidget* parent = nullptr);
    ~DisplaySettingsDialog() override;
    DisplaySettingsDialog(const DisplaySettingsDialog&)            = delete;
    DisplaySettingsDialog& operator=(const DisplaySettingsDialog&) = delete;
    DisplaySettingsDialog(DisplaySettingsDialog&&)                 = delete;
    DisplaySettingsDialog& operator=(DisplaySettingsDialog&&)      = delete;

    /// RocketPanel.showDisplaySettingsDialog(): the dialog over @p panel, modal, parented to
    /// @p parent (the panel's window), made for the call (ModalDialog: a parent destroyed while it
    /// is open takes it along); once it has closed, the panel's colours again
    /// (RocketPanel::updateBackgroundColors(), updateTextColors(): a new application default) and
    /// its figures (updateFigures()), unless the panel went meanwhile.
    static void showDialog(QWidget* parent, RocketPanel& panel, const GuiServices& services);

    /// The tab widget ("tabbedPane").
    [[nodiscard]] QTabWidget& tabs() const noexcept { return *m_tabs; }
    /// The General tab ("generalPanel").
    [[nodiscard]] QWidget& generalPanel() const noexcept { return *m_generalPanel; }
    /// The label of @p item's row.
    [[nodiscard]] QLabel& label(DesignViewColors::Item item) const;
    /// The colour button of @p item's row.
    [[nodiscard]] ColorChooserButton& colorButton(DesignViewColors::Item item) const;
    /// The reset button of @p item's row.
    [[nodiscard]] QPushButton& resetButton(DesignViewColors::Item item) const;
    /// "Save as Default".
    [[nodiscard]] QPushButton& saveAsDefaultButton() const noexcept { return *m_saveAsDefault; }
    /// "OK".
    [[nodiscard]] QPushButton& okButton() const noexcept { return *m_ok; }
    /// "Cancel".
    [[nodiscard]] QPushButton& cancelButton() const noexcept { return *m_cancel; }

    /// The colour the design view shows for @p item while the document has none of its own: the
    /// application's default, else the theme's (DesignViewColors::applicationDefault(), else
    /// themeColor() of the application palette).
    [[nodiscard]] QColor colorWithoutDocumentColor(DesignViewColors::Item item) const;
    /// Whether every colour button shows the colour without a document colour
    /// (areSettingsAtDefault(), its part of kColorItems; compared without the alpha).
    [[nodiscard]] bool areSettingsAtDefault() const;
    /// How many clicks of "Save as Default" in a row found the settings at the defaults
    /// (defaultStateClickCount).
    [[nodiscard]] int defaultStateClickCount() const noexcept { return m_defaultStateClicks; }
    /// Whether Cancel marks the design saved again (originalDocumentWasSaved): the design was
    /// saved when the dialog was made, no component and no simulation of it changed since, and
    /// its preferences but the colours the dialog puts back are as they were then (see the class
    /// comment).
    [[nodiscard]] bool isOriginallySaved() const;

    /// The colour @p color chosen for @p item (the colour button's colorChosen()): stored, the
    /// reset button and the view updated (see the class comment).
    void colorChosen(DesignViewColors::Item item, const QColor& color);
    /// The reset button of @p item (see the class comment).
    void resetColor(DesignViewColors::Item item);
    /// "Save as Default" (see the class comment).
    void handleSaveAsDefault();
    /// OK: keeps the changes and closes.
    void ok();
    /// Cancel: puts the colours and the saved state back and closes (once).
    void cancel();
    /// Escape and the close button: Cancel, a failure of it reported through Guard (context
    /// "cancelButton").
    void reject() override;

private:
    /// A colour's row of the General tab.
    struct Row
    {
        QLabel*             label = nullptr;
        ColorChooserButton* color = nullptr;
        QPushButton*        reset = nullptr;
    };

    /// Makes @p item's row in the General tab's @p grid at @p gridRow.
    void makeRow(QGridLayout& grid, DesignViewColors::Item item, int gridRow);
    /// The row of @p item.
    [[nodiscard]] const Row& row(DesignViewColors::Item item) const;
    /// The reset button of @p item enabled while the document has a colour of its own
    /// (updateResetButtonState()).
    void updateResetButton(DesignViewColors::Item item);
    /// The design view's colours again (update2DView(), updateTextColors()).
    void updateView();
    /// saveAsDefaults(): each colour shown as the application's default, or none for the theme's.
    void saveAsDefaults();
    /// The document's preferences.
    [[nodiscard]] DocumentPreferences& documentPreferences() const;
    /// A change of the document while the dialog is open (@p event): a component's or a
    /// simulation's means the design is no longer what was saved, which Cancel then does not mark
    /// saved again.
    void documentChanged(const DocumentChangeEvent& event);

    GuiServices           m_services;
    OpenRocketDocument*   m_document;
    QPointer<RocketPanel> m_panel;
    /// Whether the document was saved when the dialog was made (originalDocumentWasSaved), and
    /// no component and no simulation of it changed since.
    bool m_originallySaved;
    /// The document's stored values of the colours when the dialog was made, in the order of
    /// kColorItems (nullopt: none), which Cancel puts back.
    std::array<std::optional<DocumentPreferences::Value>, kColorItems.size()> m_originals;
    /// The document's other preferences (all but the colours of kColorItems) when the dialog was
    /// made, which Cancel does not put back: a change of them keeps the design unsaved
    /// (isOriginallySaved()).
    DocumentPreferences::Map            m_otherPreferences;
    QTabWidget*                         m_tabs{nullptr};
    QWidget*                            m_generalPanel{nullptr};
    std::array<Row, kColorItems.size()> m_rows{};
    QPushButton*                        m_saveAsDefault{nullptr};
    QPushButton*                        m_ok{nullptr};
    QPushButton*                        m_cancel{nullptr};
    /// The easter egg's count (defaultStateClickCount).
    int m_defaultStateClicks{0};
    /// Whether Cancel ran (cancelling).
    bool m_cancelling{false};
    /// The document's changes while the dialog lives (documentChanged()).
    Signal<const DocumentChangeEvent&>::ScopedConnection m_documentChanges;
};

}  // namespace QtRocket::Gui

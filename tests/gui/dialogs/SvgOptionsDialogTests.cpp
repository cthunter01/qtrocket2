// The SVG Export Options dialog (dialogs/SvgOptionsDialog) against OpenRocket's SvgOptionsDialog
// (swing gui/export/SvgOptionsDialog.java) and its texts (core l10n/messages.properties): every
// expectation names the Java line it is read from. svg_options_dialog_golden_tests.cpp compares
// the dialog, in the same form (svgOptionsDialogLines(), SvgOptionsDialogTestSupport.h), with a
// walk of OpenRocket's own dialog over an example design (SvgOptionsDialogPins.h).
//
// The design: a new rocket's stage with a nose cone and a body tube holding a fin set and a
// parachute, and a booster stage with a body tube. The export offers all of them but the
// parachute (SvgRocketPartsExporter::collectExportableComponents()).

#include "QtRocket/gui/dialogs/SvgOptionsDialog.h"

#include <algorithm>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <QCheckBox>
#include <QColor>
#include <QCoreApplication>
#include <QDialog>
#include <QLineEdit>
#include <QList>
#include <QModelIndex>
#include <QObject>
#include <QPoint>
#include <QPushButton>
#include <QSize>
#include <QSplitter>
#include <QString>
#include <QStringList>
#include <QTabWidget>
#include <QTest>
#include <QTranslator>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>

#include "ForwardingUserPrompts.h"
#include "GuiTestSupport.h"
#include "NextModalDialog.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/file/svg/SvgExportOptions.h"
#include "QtRocket/file/svg/SvgRocketPartsExporter.h"
#include "QtRocket/gui/dialogs/SvgOptionPanel.h"
#include "QtRocket/gui/tree/SelectableComponentTreeView.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/ColorChooserButton.h"
#include "QtRocket/gui/widgets/UnitSpinBox.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/Parachute.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/TrapezoidFinSet.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Uuid.h"
#include "ScriptedUserPrompts.h"
#include "dialogs/SvgOptionsDialogTestSupport.h"
#include "dialogs/simulation/SimulationDialogWalk.h"
#include "widgets/WidgetTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using Gui::Test::ScriptedUserPrompts;
using Lines   = std::vector<std::string>;
using Request = UserPrompts::SvgExportOptionsRequest;
using Choice  = UserPrompts::SvgExportChoice;

/// The options OpenRocket starts with (the goldens' option set "dialog").
[[nodiscard]] SvgExportOptions defaultOptions()
{
    return {Color{0, 0, 0}, 0.1, false, Color{128, 128, 128}, 2.0, true, Color{0, 0, 0}, 0.01};
}

/// Prompts that keep the parent of every message they are shown, and pass everything on.
class MessageParents final : public Gui::Test::ForwardingUserPrompts
{
public:
    using ForwardingUserPrompts::ForwardingUserPrompts;

    void showMessage(QWidget* parent, const Message& message) override
    {
        m_parents.push_back(parent);
        ForwardingUserPrompts::showMessage(parent, message);
    }

    [[nodiscard]] const std::vector<const QWidget*>& parents() const noexcept { return m_parents; }

private:
    std::vector<const QWidget*> m_parents;
};

/// The design of this file's comment and a request for it.
class SvgOptionsDialogTest : public Gui::Test::GuiTest
{
protected:
    void SetUp() override
    {
        Gui::Test::GuiTest::SetUp();
        m_document = OpenRocketDocumentFactory::createNewRocket();
        Rocket& r  = m_document->getRocket();
        m_stage    = &r.getChild(0);
        m_noseCone = &m_stage->addChild(std::make_unique<NoseCone>());
        m_bodyTube = &m_stage->addChild(std::make_unique<BodyTube>());
        m_fins     = &m_bodyTube->addChild(std::make_unique<TrapezoidFinSet>());
        m_chute    = &m_bodyTube->addChild(std::make_unique<Parachute>());
        m_booster  = &r.addChild(std::make_unique<AxialStage>());
        m_booster->setName("Booster");
        m_boosterTube = &m_booster->addChild(std::make_unique<BodyTube>());
        m_boosterTube->setName("Booster tube");
    }

    void TearDown() override
    {
        m_document.reset();
        Gui::Test::GuiTest::TearDown();
    }

    [[nodiscard]] Rocket& rocket() const { return m_document->getRocket(); }

    /// The ids of @p components, in their order.
    [[nodiscard]] static std::vector<Uuid> ids(
        const std::vector<const RocketComponent*>& components)
    {
        std::vector<Uuid> result;
        result.reserve(components.size());
        for (const RocketComponent* const component : components)
        {
            result.push_back(component->getId());
        }
        return result;
    }

    /// What the export offers of the design, in tree order: all but the parachute.
    [[nodiscard]] std::vector<Uuid> exportable() const
    {
        return SvgRocketPartsExporter::collectExportableComponents(rocket());
    }

    /// The request of BasicFrame.exportSvgProfilesAction() for the design, with @p initial
    /// selected and the fields showing @p options.
    [[nodiscard]] Request request(const std::vector<Uuid>& initial,
                                  const SvgExportOptions&  options = defaultOptions()) const
    {
        return {.document         = m_document.get(),
                .preferences      = &m_preferences,
                .offered          = exportable(),
                .initialSelection = initial,
                .options          = options};
    }

    /// The names of the components with the ids @p selected, in their order.
    [[nodiscard]] Lines names(const std::vector<Uuid>& selected) const
    {
        Lines result;
        for (const Uuid& id : selected)
        {
            const RocketComponent* const component = rocket().findComponent(id);
            result.push_back(component != nullptr ? component->getName() : "<gone>");
        }
        return result;
    }

    /// The design's components, in tree order.
    [[nodiscard]] std::vector<const RocketComponent*> everyComponent() const
    {
        return {&rocket(), m_stage, m_noseCone, m_bodyTube,
                m_fins,    m_chute, m_booster,  m_boosterTube};
    }

    /// The names of the design's components that have a row in @p dialog's tree, in tree order.
    [[nodiscard]] Lines shownNames(const SvgOptionsDialog& dialog) const
    {
        Lines result;
        for (const RocketComponent* const component : everyComponent())
        {
            if (dialog.componentTree().rowOf(component->getId()).isValid())
            {
                result.push_back(component->getName());
            }
        }
        return result;
    }

    /// The names of the design's components that @p dialog's tree offers, in tree order.
    [[nodiscard]] Lines offeredNames(const SvgOptionsDialog& dialog) const
    {
        Lines result;
        for (const RocketComponent* const component : everyComponent())
        {
            if (dialog.componentTree().isOffered(component->getId()))
            {
                result.push_back(component->getName());
            }
        }
        return result;
    }

    std::unique_ptr<OpenRocketDocument> m_document;
    InMemoryPreferences                 m_preferences;
    RocketComponent*                    m_stage       = nullptr;
    RocketComponent*                    m_noseCone    = nullptr;
    RocketComponent*                    m_bodyTube    = nullptr;
    RocketComponent*                    m_fins        = nullptr;
    RocketComponent*                    m_chute       = nullptr;
    RocketComponent*                    m_booster     = nullptr;
    RocketComponent*                    m_boosterTube = nullptr;
};

/// Types @p text over the text of @p spinBox, as a user does, without pressing Return.
void typeOver(const UnitSpinBox& spinBox, const QString& text)
{
    QLineEdit* const editor = Gui::Test::editorOf(spinBox);
    ASSERT_NE(editor, nullptr);
    editor->selectAll();
    editor->insert(text);
}

/// Clicks the row of the component @p id in @p dialog's tree, as a user does.
void clickRow(const SvgOptionsDialog& dialog, const Uuid& id)
{
    SelectableComponentTreeView& tree = dialog.componentTree();
    const QModelIndex            row  = tree.rowOf(id);
    ASSERT_TRUE(row.isValid());
    tree.scrollTo(row);
    QTest::mouseClick(tree.viewport(), Qt::LeftButton, Qt::NoModifier,
                      tree.visualRect(row).center());
}

/// The dialog a NextModalDialog hands over.
[[nodiscard]] SvgOptionsDialog* asSvgOptionsDialog(QWidget& widget)
{
    auto* const dialog = qobject_cast<SvgOptionsDialog*>(&widget);
    EXPECT_NE(dialog, nullptr);
    return dialog;
}

/// What a test does with the open dialog.
using DialogAction = std::function<void(SvgOptionsDialog&)>;

/// SvgOptionsDialog::ask() of @p request over @p parent, the open dialog handed to @p action.
[[nodiscard]] std::optional<Choice> askWith(QWidget* parent, const Request& request,
                                            UserPrompts& prompts, const DialogAction& action)
{
    const Gui::Test::NextModalDialog answer([&action](QWidget& widget) {
        if (SvgOptionsDialog* const dialog = asSvgOptionsDialog(widget); dialog != nullptr)
        {
            action(*dialog);
        }
    });
    std::optional<Choice>            choice = SvgOptionsDialog::ask(parent, request, prompts);
    EXPECT_TRUE(answer.acted());
    return choice;
}

/// The answer @p choice; without one, a failure and an answer without a component.
[[nodiscard]] Choice answerOf(const std::optional<Choice>& choice)
{
    if (!choice.has_value())
    {
        ADD_FAILURE() << "the dialog gave no answer";
        return {.options = defaultOptions(), .componentIds = {}};
    }
    return *choice;
}

TEST_F(SvgOptionsDialogTest, ShowsJavasDialogFromTheTitleToTheButtons)
{
    ScriptedUserPrompts    prompts;
    const SvgOptionsDialog dialog(request(ids({m_fins, m_chute, m_noseCone})), prompts);
    // NOLINTBEGIN(bugprone-suspicious-missing-comma): clang-format splits the long lines
    const Lines expected{
        // The dialog's title (SvgOptionsDialog.java:50), tr() here (the bug below), and its
        // modality (:50, the constructor's "true").
        "TITLE SVG Export Options",
        "MODAL true",
        // optionsPanel = new SVGOptionPanel(true) (:52): SvgOptionPanelTests has its lines.
        "LABEL Stroke color: tip=The color of the lines in the SVG image.",
        "COLOR 0,0,0,255 tip=The color of the lines in the SVG image.",
        "LABEL Stroke width: tip=The width of the lines in the SVG image in millimeters.",
        "SPINNER 0.1 tip=The width of the lines in the SVG image in millimeters.",
        "UNIT mm",
        "CHECK Draw center crosshair selected=false tip=Toggle whether exported SVGs include "
        "crosshair guides for alignment.",
        "LABEL Crosshair color: disabled tip=Color used for the center crosshair guide.",
        "COLOR 128,128,128,255 disabled tip=Color used for the center crosshair guide.",
        "LABEL Crosshair size: disabled tip=The length of one full crosshair line in millimeters.",
        "SPINNER 0.2 disabled tip=The length of one full crosshair line in millimeters.",
        "UNIT cm disabled",
        "CHECK Show component names selected=true tip=Toggle whether exported SVGs include text "
        "labels identifying each component.",
        "LABEL Label color: tip=The color of the component name labels.",
        "COLOR 0,0,0,255 tip=The color of the component name labels.",
        "LABEL Part spacing: tip=Spacing between parts in the exported SVG.",
        "SPINNER 1 tip=Spacing between parts in the exported SVG.",
        "UNIT cm",
        // tabbedPane.addTab(trans.get("SVGOptionPanel.tab.components"), ...) (:93-94;
        // messages.properties:1290), the one tab.
        "TABS [Components] selected=0",
        // The tree (:67): the components offered (:55), the parachute not; of the initial
        // selection those that are offered (:57-65).
        "TREE Rocket",
        "TREE   Sustainer",
        "TREE     Nose Cone selected",
        "TREE     Body Tube",
        "TREE       Trapezoidal Fin Set selected",
        "TREE       Parachute disabled",
        "TREE   Booster",
        "TREE     Booster tube",
        // The buttons below the tree (:84-85; messages.properties:1286-1287), then Cancel before
        // OK (:106-107 and :140-141).
        "BUTTON Select All",
        "BUTTON Select None",
        "BUTTON Cancel",
        "BUTTON OK",
        // No default button (Java sets none).
        "DEFAULT none",
        // setSize(Math.max(600, getWidth()), getHeight()) (:146-148).
        "WIDTH >=600",
        // getSelectedComponents() (:218-230): the initial selection, in its order.
        "SELECTED Trapezoidal Fin Set | Nose Cone",
    };
    // NOLINTEND(bugprone-suspicious-missing-comma)
    Gui::Test::expectSameLines(Gui::Test::svgOptionsDialogLines(dialog), expected);
}

/// A translation of the dialog and of its options' panel: every text of their two contexts becomes
/// "<text>", so that a test sees which texts a translator is asked for. A text that does not go
/// through tr() stays as it is.
class BracketTranslator final : public QTranslator
{
public:
    [[nodiscard]] QString translate(const char* context, const char* sourceText,
                                    const char* /*disambiguation*/, int /*n*/) const override
    {
        const QString asked = QString::fromUtf8(context);
        if (asked != QString::fromUtf8(SvgOptionsDialog::staticMetaObject.className()) &&
            asked != QString::fromUtf8(SvgOptionPanel::staticMetaObject.className()))
        {
            return {};
        }
        return QStringLiteral("<") + QString::fromUtf8(sourceText) + QStringLiteral(">");
    }

    [[nodiscard]] bool isEmpty() const override { return false; }
};

/// Installs a BracketTranslator for as long as it lives. It is made before the dialogs it
/// translates and goes after them.
class InstalledBracketTranslator
{
public:
    InstalledBracketTranslator() { QCoreApplication::installTranslator(&m_translator); }
    ~InstalledBracketTranslator() { QCoreApplication::removeTranslator(&m_translator); }
    InstalledBracketTranslator(const InstalledBracketTranslator&)            = delete;
    InstalledBracketTranslator& operator=(const InstalledBracketTranslator&) = delete;
    InstalledBracketTranslator(InstalledBracketTranslator&&)                 = delete;
    InstalledBracketTranslator& operator=(InstalledBracketTranslator&&)      = delete;

private:
    BracketTranslator m_translator;
};

// OpenRocket bug (to be numbered): SvgOptionsDialog's title and buttons are hard-coded English; no
// Escape.
TEST_F(SvgOptionsDialogTest, TheTitleAndTheButtonsAreTranslatableTexts)
{
    // Java: super(owner, "SVG Export Options", true) (SvgOptionsDialog.java:50), new
    // JButton("Cancel") and new JButton("OK") (:106-107), literals. Here they are tr() texts,
    // whose source texts are Java's and which a translation reaches.
    ScriptedUserPrompts prompts;
    {
        const SvgOptionsDialog dialog(request({}), prompts);
        EXPECT_EQ(dialog.windowTitle(), QStringLiteral("SVG Export Options"));
        EXPECT_EQ(dialog.cancelButton().text(), QStringLiteral("Cancel"));
        EXPECT_EQ(dialog.okButton().text(), QStringLiteral("OK"));
    }
    const InstalledBracketTranslator translation;
    const SvgOptionsDialog           translated(request({}), prompts);
    EXPECT_EQ(translated.windowTitle(), QStringLiteral("<SVG Export Options>"));
    EXPECT_EQ(translated.cancelButton().text(), QStringLiteral("<Cancel>"));
    EXPECT_EQ(translated.okButton().text(), QStringLiteral("<OK>"));
}

TEST_F(SvgOptionsDialogTest, EveryOtherTextIsTranslatableTooAsOpenRocketsAre)
{
    // The texts Java takes from messages.properties (SVGOptionPanel.*: SVGOptionPanel.java:55-147,
    // SvgOptionsDialog.java:84-85, :94 and :122-128): each goes through tr() here. The numbers and
    // the units are none of the dialog's texts.
    ScriptedUserPrompts              prompts;
    const InstalledBracketTranslator translation;
    const SvgOptionsDialog           dialog(request({}), prompts);
    // NOLINTBEGIN(bugprone-suspicious-missing-comma): clang-format splits the long lines
    const Lines expected{
        "LABEL <Stroke color:> tip=<The color of the lines in the SVG image.>",
        "COLOR 0,0,0,255 tip=<The color of the lines in the SVG image.>",
        "LABEL <Stroke width:> tip=<The width of the lines in the SVG image in millimeters.>",
        "SPINNER 0.1 tip=<The width of the lines in the SVG image in millimeters.>",
        "UNIT mm",
        "CHECK <Draw center crosshair> selected=false tip=<Toggle whether exported SVGs include "
        "crosshair guides for alignment.>",
        "LABEL <Crosshair color:> disabled tip=<Color used for the center crosshair guide.>",
        "COLOR 128,128,128,255 disabled tip=<Color used for the center crosshair guide.>",
        "LABEL <Crosshair size:> disabled tip=<The length of one full crosshair line in "
        "millimeters.>",
        "SPINNER 0.2 disabled tip=<The length of one full crosshair line in millimeters.>",
        "UNIT cm disabled",
        "CHECK <Show component names> selected=true tip=<Toggle whether exported SVGs include text "
        "labels identifying each component.>",
        "LABEL <Label color:> tip=<The color of the component name labels.>",
        "COLOR 0,0,0,255 tip=<The color of the component name labels.>",
        "LABEL <Part spacing:> tip=<Spacing between parts in the exported SVG.>",
        "SPINNER 1 tip=<Spacing between parts in the exported SVG.>",
        "UNIT cm",
    };
    // NOLINTEND(bugprone-suspicious-missing-comma)
    Gui::Test::expectSameLines(Gui::Test::svgOptionPanelLines(dialog.optionsPanel()), expected);
    EXPECT_EQ(dialog.tabbedPane().tabText(0), QStringLiteral("<Components>"));
    EXPECT_EQ(dialog.selectAllButton().text(), QStringLiteral("<Select All>"));
    EXPECT_EQ(dialog.selectNoneButton().text(), QStringLiteral("<Select None>"));
    const UserPrompts::Message message = SvgOptionsDialog::noSelectionMessage();
    EXPECT_EQ(message.title, QStringLiteral("<No Components Selected>"));
    EXPECT_EQ(message.lines,
              QStringList{QStringLiteral("<Please select at least one component to export.>")});
}

TEST_F(SvgOptionsDialogTest, NamesItsWidgetsAfterJavasFieldsAndVariables)
{
    // SvgOptionsDialog.java:42-45 (the fields) and :76-107 (initialize()'s variables).
    ScriptedUserPrompts    prompts;
    const SvgOptionsDialog dialog(request({}), prompts);
    EXPECT_EQ(dialog.objectName(), QStringLiteral("SvgOptionsDialog"));
    EXPECT_EQ(dialog.optionsPanel().objectName(), QStringLiteral("optionsPanel"));
    EXPECT_EQ(dialog.componentTree().objectName(), QStringLiteral("componentTree"));
    EXPECT_EQ(dialog.tabbedPane().objectName(), QStringLiteral("tabbedPane"));
    EXPECT_EQ(dialog.splitPane().objectName(), QStringLiteral("splitPane"));
    ASSERT_EQ(dialog.tabbedPane().count(), 1);
    EXPECT_EQ(dialog.tabbedPane().widget(0)->objectName(), QStringLiteral("componentsTabPanel"));
    EXPECT_EQ(dialog.selectAllButton().objectName(), QStringLiteral("selectAllButton"));
    EXPECT_EQ(dialog.selectNoneButton().objectName(), QStringLiteral("selectNoneButton"));
    EXPECT_EQ(dialog.cancelButton().objectName(), QStringLiteral("cancel"));
    EXPECT_EQ(dialog.okButton().objectName(), QStringLiteral("ok"));
    EXPECT_FALSE(dialog.isConfirmed());
}

TEST_F(SvgOptionsDialogTest, PutsTheOptionsLeftOfTheTabsAndCancelBeforeOk)
{
    ScriptedUserPrompts prompts;
    SvgOptionsDialog    dialog(request({}), prompts);
    ASSERT_TRUE(Gui::Test::showActive(dialog));
    // JSplitPane(HORIZONTAL_SPLIT, optionsPanel, tabbedPane) (SvgOptionsDialog.java:98).
    const QSplitter& split = dialog.splitPane();
    EXPECT_EQ(split.orientation(), Qt::Horizontal);
    ASSERT_EQ(split.count(), 2);
    EXPECT_EQ(split.widget(0), &dialog.optionsPanel());
    EXPECT_EQ(split.widget(1), &dialog.tabbedPane());
    EXPECT_FALSE(split.childrenCollapsible());
    // setResizeWeight(0.4) (:100): both sides stretch, 2 parts to the options and 3 to the tabs
    // (a QSplitter shares a change of its width by the sides' widths: the dialog's deviation).
    EXPECT_EQ(dialog.optionsPanel().sizePolicy().horizontalStretch(), 2);
    EXPECT_EQ(dialog.tabbedPane().sizePolicy().horizontalStretch(), 3);
    // setDividerLocation(300) (:99): the options are 300 pixels wide when the dialog opens, or
    // as wide as their fields need at least.
    const int left = std::max(SvgOptionsDialog::kDividerLocation,
                              dialog.optionsPanel().minimumSizeHint().width());
    EXPECT_EQ(SvgOptionsDialog::kDividerLocation, 300);
    EXPECT_EQ(dialog.optionsPanel().width(), left);
    EXPECT_EQ(split.sizes().value(0), left);
    // pack(), then at least 600 pixels wide (:144-148).
    EXPECT_EQ(SvgOptionsDialog::kMinimumWidth, 600);
    EXPECT_GE(dialog.width(), 600);
    EXPECT_GE(dialog.width(), dialog.minimumSizeHint().width());

    const auto place = [&dialog](const QWidget& widget) {
        return widget.mapTo(&dialog, widget.rect().topLeft());
    };
    // The tree over "Select All" and "Select None", at the left (:76-90).
    const QPoint tree       = place(dialog.componentTree());
    const QPoint selectAll  = place(dialog.selectAllButton());
    const QPoint selectNone = place(dialog.selectNoneButton());
    EXPECT_GT(selectAll.y(), tree.y() + dialog.componentTree().height() - 1);
    EXPECT_EQ(selectAll.y(), selectNone.y());
    EXPECT_EQ(selectNone.x() - (selectAll.x() + dialog.selectAllButton().width()),
              SvgOptionsDialog::kButtonGap);
    // EmptyBorder(0, 0, 0, 10) around the tree's scroll pane (:79): 10 pixels to its right.
    const QWidget* const treePanel = dialog.componentTree().parentWidget();
    ASSERT_NE(treePanel, nullptr);
    EXPECT_EQ(treePanel->width() - dialog.componentTree().geometry().right() - 1,
              SvgOptionsDialog::kTreeGap);
    EXPECT_EQ(dialog.componentTree().geometry().left(), 0);
    // Cancel, then OK, at the right, below everything (:105-107 and :140-142).
    const QPoint cancel = place(dialog.cancelButton());
    const QPoint ok     = place(dialog.okButton());
    EXPECT_EQ(cancel.y(), ok.y());
    EXPECT_GT(cancel.y(), selectAll.y() + dialog.selectAllButton().height() - 1);
    EXPECT_EQ(ok.x() - (cancel.x() + dialog.cancelButton().width()), SvgOptionsDialog::kButtonGap);
    EXPECT_EQ(dialog.width() - (ok.x() + dialog.okButton().width()), SvgOptionsDialog::kButtonGap);
    EXPECT_GT(cancel.x(), selectNone.x());
    dialog.close();
}

TEST_F(SvgOptionsDialogTest, AChangeOfItsWidthIsSharedInProportionToTheSidesWidths)
{
    // setResizeWeight(0.4) (SvgOptionsDialog.java:100): Java gives the options 40 % of a change of
    // the dialog's width, 80 pixels of 200, wherever the divider is. A QSplitter whose sizes were
    // set shares the change by them, whatever the stretch factors: the dialog's deviation. The
    // divider is put where both sides are wider than they need to be in any style.
    constexpr int       kLeft   = 600;
    constexpr int       kChange = 200;
    ScriptedUserPrompts prompts;
    SvgOptionsDialog    dialog(request({}), prompts);
    ASSERT_TRUE(Gui::Test::showActive(dialog));
    const QSize wide(1000, dialog.height());
    dialog.resize(wide);
    QCoreApplication::processEvents();
    QSplitter& split = dialog.splitPane();
    const int  total = split.sizes().value(0) + split.sizes().value(1);
    ASSERT_GT(total, kLeft);
    split.setSizes({kLeft, total - kLeft});
    ASSERT_EQ(split.sizes(), (QList<int>{kLeft, total - kLeft}));

    dialog.resize(wide.width() + kChange, wide.height());
    QCoreApplication::processEvents();
    EXPECT_EQ(split.sizes().value(0) + split.sizes().value(1), total + kChange);
    EXPECT_NEAR(split.sizes().value(0), kLeft + (static_cast<double>(kLeft * kChange) / total),
                1.0);

    // The way back takes from each side what it was given.
    dialog.resize(wide);
    QCoreApplication::processEvents();
    EXPECT_EQ(split.sizes(), (QList<int>{kLeft, total - kLeft}));
    dialog.close();
}

TEST_F(SvgOptionsDialogTest, OffersExactlyTheRequestsComponents)
{
    // exportableComponents (SvgOptionsDialog.java:55) are the enabled rows of the tree (:67); the
    // request brings them.
    ScriptedUserPrompts    prompts;
    const SvgOptionsDialog dialog(request({}), prompts);
    // Every component has its row; the parachute's is not offered.
    EXPECT_EQ(shownNames(dialog),
              (Lines{"Rocket", "Sustainer", "Nose Cone", "Body Tube", "Trapezoidal Fin Set",
                     "Parachute", "Booster", "Booster tube"}));
    EXPECT_EQ(offeredNames(dialog), (Lines{"Rocket", "Sustainer", "Nose Cone", "Body Tube",
                                           "Trapezoidal Fin Set", "Booster", "Booster tube"}));
    EXPECT_FALSE(dialog.componentTree().isOffered(m_chute->getId()));

    // Another request, other rows: the dialog collects nothing itself.
    Request few = request({});
    few.offered = ids({m_boosterTube, m_noseCone});
    const SvgOptionsDialog  other(few, prompts);
    const std::vector<Uuid> offered = few.offered;
    EXPECT_EQ(shownNames(other).size(), 8U);
    EXPECT_EQ(offeredNames(other), (Lines{"Nose Cone", "Booster tube"}));
    // "Select All" follows the request's order.
    other.selectAllButton().click();
    EXPECT_EQ(other.selectedComponentIds(), offered);
}

TEST_F(SvgOptionsDialogTest, StartsWithTheOfferedComponentsOfTheInitialSelection)
{
    // SvgOptionsDialog.java:57-65: the components selected in the design that the export offers,
    // in their order; the parachute is left out.
    ScriptedUserPrompts    prompts;
    const SvgOptionsDialog dialog(request(ids({m_boosterTube, m_chute, &rocket(), m_fins})),
                                  prompts);
    EXPECT_EQ(names(dialog.selectedComponentIds()),
              (Lines{"Booster tube", "Rocket", "Trapezoidal Fin Set"}));
    // None selected in the design: none here (:60, the null or empty list).
    const SvgOptionsDialog none(request({}), prompts);
    EXPECT_TRUE(none.selectedComponentIds().empty());
    const SvgOptionsDialog chuteOnly(request(ids({m_chute})), prompts);
    EXPECT_TRUE(chuteOnly.selectedComponentIds().empty());
}

TEST_F(SvgOptionsDialogTest, SelectAllSelectsEveryOfferedComponentAndSelectNoneNone)
{
    // selectAllComponents() (SvgOptionsDialog.java:235-238): setSelectionPaths() of the
    // exportable components, in their order, the tree's: the Rocket first, unlike the tree's
    // Ctrl+A. selectNoneComponents() (:243-245): clearSelection().
    ScriptedUserPrompts    prompts;
    const SvgOptionsDialog dialog(request(ids({m_fins})), prompts);
    dialog.selectAllButton().click();
    EXPECT_EQ(dialog.selectedComponentIds(), exportable());
    EXPECT_EQ(names(dialog.selectedComponentIds()),
              (Lines{"Rocket", "Sustainer", "Nose Cone", "Body Tube", "Trapezoidal Fin Set",
                     "Booster", "Booster tube"}));
    EXPECT_EQ(Gui::Test::svgOptionsSelectionLine(dialog),
              "SELECTED Rocket | Sustainer | Nose Cone | Body Tube | Trapezoidal Fin Set | "
              "Booster | Booster tube");
    dialog.selectNoneButton().click();
    EXPECT_TRUE(dialog.selectedComponentIds().empty());
    EXPECT_EQ(Gui::Test::svgOptionsSelectionLine(dialog), "SELECTED");
    // Again, after a selection of the user's.
    dialog.componentTree().setSelectedComponentIds(ids({m_boosterTube, m_noseCone}));
    dialog.selectAllButton().click();
    EXPECT_EQ(dialog.selectedComponentIds(), exportable());
    // Neither closes the dialog or asks anything.
    EXPECT_FALSE(dialog.isConfirmed());
    EXPECT_TRUE(prompts.prompts().empty());
}

TEST_F(SvgOptionsDialogTest, TheAnswerKeepsTheOrderOfTheSelection)
{
    // getSelectedComponents() (SvgOptionsDialog.java:218-230): getSelectionPaths(), the order the
    // rows were selected in. A click toggles a row (ToggleTreeSelectionModel).
    ScriptedUserPrompts prompts;
    const Choice        choice = answerOf(
        askWith(nullptr, request(ids({m_fins})), prompts, [this](SvgOptionsDialog& dialog) {
            clickRow(dialog, m_boosterTube->getId());
            clickRow(dialog, m_noseCone->getId());
            // Not offered: the click selects nothing.
            clickRow(dialog, m_chute->getId());
            clickRow(dialog, rocket().getId());
            // A second click takes a row out again.
            clickRow(dialog, m_fins->getId());
            dialog.okButton().click();
        }));
    EXPECT_EQ(names(choice.componentIds), (Lines{"Booster tube", "Nose Cone", "Rocket"}));
    EXPECT_TRUE(choice.options == defaultOptions());
    EXPECT_TRUE(prompts.prompts().empty());
}

TEST_F(SvgOptionsDialogTest, OkWithNoComponentSelectedWarnsAndStaysOpen)
{
    // SvgOptionsDialog.java:118-131: JOptionPane.showMessageDialog(SvgOptionsDialog.this,
    // SVGOptionPanel.noSelection.message, SVGOptionPanel.noSelection.title, WARNING_MESSAGE) and
    // return (messages.properties:1288-1289).
    ScriptedUserPrompts    scripted;
    MessageParents         prompts(scripted);
    const SvgOptionsDialog dialog(request({}), prompts);
    dialog.okButton().click();
    EXPECT_FALSE(dialog.isConfirmed());
    EXPECT_EQ(dialog.result(), QDialog::Rejected);
    ASSERT_EQ(scripted.prompts().size(), 1U);
    const ScriptedUserPrompts::Prompt& message = scripted.prompts().front();
    EXPECT_EQ(message.kind, ScriptedUserPrompts::Kind::MESSAGE);
    EXPECT_EQ(message.title, QStringLiteral("No Components Selected"));
    EXPECT_EQ(message.texts,
              (QStringList{QStringLiteral("WARNING"),
                           QStringLiteral("Please select at least one component to export.")}));
    // Over the dialog itself.
    EXPECT_EQ(prompts.parents(), std::vector<const QWidget*>{&dialog});

    // "Select None" gives the same.
    dialog.selectAllButton().click();
    dialog.selectNoneButton().click();
    dialog.okButton().click();
    EXPECT_FALSE(dialog.isConfirmed());
    EXPECT_EQ(scripted.prompts().size(), 2U);

    // With a component selected OK closes the dialog, without a message.
    dialog.selectAllButton().click();
    dialog.okButton().click();
    EXPECT_TRUE(dialog.isConfirmed());
    EXPECT_EQ(dialog.result(), QDialog::Accepted);
    EXPECT_EQ(scripted.prompts().size(), 2U);
}

TEST_F(SvgOptionsDialogTest, TheWarningLeavesTheOpenDialogToBeAnswered)
{
    // The question as a whole: OK with none selected keeps the dialog open, and the next OK
    // answers it.
    ScriptedUserPrompts prompts;
    const Choice        choice =
        answerOf(askWith(nullptr, request({}), prompts, [this](SvgOptionsDialog& dialog) {
            dialog.okButton().click();
            EXPECT_TRUE(dialog.isVisible());
            clickRow(dialog, m_noseCone->getId());
            dialog.okButton().click();
        }));
    EXPECT_EQ(names(choice.componentIds), Lines{"Nose Cone"});
    ASSERT_EQ(prompts.prompts().size(), 1U);
    EXPECT_EQ(prompts.prompts().front().title, QStringLiteral("No Components Selected"));
}

/// Edits every field of @p dialog as a user does (three colours through the prompts, the
/// crosshair's box, 0.25 mm, 0.5 cm and, left pending, a spacing of 0) and clicks OK.
void editEveryFieldAndConfirm(const SvgOptionsDialog& dialog)
{
    const SvgOptionPanel& panel = dialog.optionsPanel();
    panel.colorChooser().click();
    panel.crosshairCheckbox().click();
    panel.crosshairColorChooser().click();
    panel.labelColorChooser().click();
    typeOver(panel.strokeWidthSpinner(), QStringLiteral("0.25"));
    QTest::keyClick(&panel.strokeWidthSpinner(), Qt::Key_Return);
    // 0.5 cm, 5 mm.
    typeOver(panel.crosshairSizeSpinner(), QStringLiteral("0.5"));
    QTest::keyClick(&panel.crosshairSizeSpinner(), Qt::Key_Return);
    // Typed and left pending: OK commits it.
    typeOver(panel.spacingSpinner(), QStringLiteral("0"));
    dialog.okButton().click();
}

TEST_F(SvgOptionsDialogTest, OkGivesTheEditedOptions)
{
    // getExportOptions() (SvgOptionsDialog.java:169-182): the panel's values when OK closes the
    // dialog (:135-137), a text still being typed with them (Java's OK takes the focus).
    ScriptedUserPrompts prompts;
    prompts.answerColor(QColor(255, 0, 0));
    prompts.answerColor(QColor(0, 0, 255));
    prompts.answerColor(QColor(0, 128, 0));
    const Choice choice =
        answerOf(askWith(nullptr, request(ids({m_noseCone})), prompts, editEveryFieldAndConfirm));
    // The goldens' option set "crosshair".
    const SvgExportOptions crosshair{Color{255, 0, 0}, 0.25, true, Color{0, 0, 255}, 5.0, true,
                                     Color{0, 128, 0}, 0.0};
    EXPECT_EQ(choice.options.getStrokeColor(), crosshair.getStrokeColor());
    EXPECT_EQ(choice.options.getStrokeWidthMm(), 0.25);
    EXPECT_TRUE(choice.options.isDrawCrosshair());
    EXPECT_EQ(choice.options.getCrosshairColor(), crosshair.getCrosshairColor());
    EXPECT_EQ(choice.options.getCrosshairSizeMm(), 5.0);
    EXPECT_TRUE(choice.options.isShowLabels());
    EXPECT_EQ(choice.options.getLabelColor(), crosshair.getLabelColor());
    EXPECT_EQ(choice.options.getPartSpacingM(), 0.0);
    EXPECT_TRUE(choice.options == crosshair);
    EXPECT_EQ(names(choice.componentIds), Lines{"Nose Cone"});
    EXPECT_EQ(prompts.unusedAnswers(), 0U);
}

TEST_F(SvgOptionsDialogTest, OkGivesTheOptionsItWasGivenWhenNothingIsEdited)
{
    // The request's values come back as they are, the doubles bit for bit: here an option set no
    // field's text holds exactly.
    ScriptedUserPrompts    prompts;
    const SvgExportOptions odd{Color{1, 2, 3},     0.123456789, true,           Color{4, 5, 6},
                               3.3333333333333335, false,       Color{7, 8, 9}, 0.0123456789};
    const Choice           choice =
        answerOf(askWith(nullptr, request(ids({m_fins, m_boosterTube}), odd), prompts,
                         [](SvgOptionsDialog& dialog) { dialog.okButton().click(); }));
    EXPECT_EQ(choice.options.getStrokeWidthMm(), 0.123456789);
    EXPECT_EQ(choice.options.getCrosshairSizeMm(), (3.3333333333333335 / 1000.0) * 1000.0);
    EXPECT_EQ(choice.options.getPartSpacingM(), 0.0123456789);
    EXPECT_TRUE(choice.options == odd.withCrosshairSize((3.3333333333333335 / 1000.0) * 1000.0));
    EXPECT_EQ(choice.componentIds, ids({m_fins, m_boosterTube}));
}

TEST_F(SvgOptionsDialogTest, CancelAndTheCloseButtonGiveNoAnswer)
{
    // Cancel: confirmed = false; dispose() (SvgOptionsDialog.java:108-114); the close button:
    // DISPOSE_ON_CLOSE (:73), confirmed still false.
    ScriptedUserPrompts prompts;
    const Request       asked = request(ids({m_noseCone}));
    EXPECT_FALSE(askWith(nullptr, asked, prompts, [](SvgOptionsDialog& dialog) {
                     dialog.selectAllButton().click();
                     dialog.cancelButton().click();
                 }).has_value());
    EXPECT_FALSE(askWith(nullptr, asked, prompts, [](SvgOptionsDialog& dialog) {
                     dialog.selectAllButton().click();
                     dialog.close();
                 }).has_value());
    EXPECT_TRUE(prompts.prompts().empty());
}

// OpenRocket bug (to be numbered): SvgOptionsDialog's title and buttons are hard-coded English; no
// Escape.
TEST_F(SvgOptionsDialogTest, EscapeClosesTheDialogWithoutAnAnswer)
{
    // Java's dialog binds no key: Escape does nothing there. Here it closes the dialog as its
    // close button does, with no answer.
    ScriptedUserPrompts prompts;
    bool                open = true;
    EXPECT_FALSE(
        askWith(nullptr, request(ids({m_noseCone})), prompts, [&open](SvgOptionsDialog& dialog) {
            QTest::keyClick(&dialog, Qt::Key_Escape);
            open = dialog.isVisible();
            EXPECT_FALSE(dialog.isConfirmed());
        }).has_value());
    EXPECT_FALSE(open);
    // From a field too: a spin box leaves Escape to the dialog.
    EXPECT_FALSE(
        askWith(nullptr, request(ids({m_noseCone})), prompts, [](SvgOptionsDialog& dialog) {
            UnitSpinBox& field = dialog.optionsPanel().strokeWidthSpinner();
            field.setFocus();
            QTest::keyClick(&field, Qt::Key_Escape);
        }).has_value());
    EXPECT_TRUE(prompts.prompts().empty());
}

// OpenRocket bug (to be numbered): SvgOptionsDialog's title and buttons are hard-coded English; no
// Escape.
TEST_F(SvgOptionsDialogTest, ReturnInAFieldCommitsItAndPressesNoButton)
{
    // No default button, as in Java (no getRootPane().setDefaultButton()): Return in a field
    // commits the field and the dialog stays open. (A QDialogButtonBox would make OK the default
    // button when the dialog is shown, and Return would answer the question.)
    ScriptedUserPrompts         prompts;
    bool                        openAfterReturn = false;
    double                      committed       = 0.0;
    const std::optional<Choice> choice          = askWith(
        nullptr, request(ids({m_noseCone})), prompts,
        [&openAfterReturn, &committed](SvgOptionsDialog& dialog) {
            const SvgOptionPanel& panel = dialog.optionsPanel();
            for (UnitSpinBox* const field : {&panel.strokeWidthSpinner(), &panel.spacingSpinner()})
            {
                field->setFocus();
                typeOver(*field, QStringLiteral("0.5"));
                QTest::keyClick(field, Qt::Key_Return);
                QTest::keyClick(field, Qt::Key_Enter);
            }
            QCoreApplication::processEvents();
            openAfterReturn = dialog.isVisible() && !dialog.isConfirmed();
            committed       = dialog.exportOptions().getStrokeWidthMm();
            // On the tree and on the dialog itself Return presses nothing either.
            dialog.componentTree().setFocus();
            QTest::keyClick(&dialog.componentTree(), Qt::Key_Return);
            QTest::keyClick(&dialog, Qt::Key_Return);
            openAfterReturn = openAfterReturn && dialog.isVisible();
            dialog.cancelButton().click();
        });
    EXPECT_TRUE(openAfterReturn);
    EXPECT_EQ(committed, 0.5);
    EXPECT_FALSE(choice.has_value());
    // No colour button was pressed either.
    EXPECT_TRUE(prompts.prompts().empty());
}

TEST_F(SvgOptionsDialogTest, WritesNoPreference)
{
    // Java's OK stores the part spacing and the crosshair size (optionsPanel.storePreferences(),
    // SvgOptionsDialog.java:135) and its caller the other six; here the caller of
    // UserPrompts::askSvgExportOptions() stores all eight from the answer, and the dialog none.
    ScriptedUserPrompts prompts;
    prompts.answerColor(QColor(9, 9, 9));
    ASSERT_TRUE(m_preferences.keys().empty());
    ASSERT_TRUE(m_preferences.childrenNames().empty());
    const Choice choice = answerOf(
        askWith(nullptr, request(ids({m_noseCone})), prompts, [](SvgOptionsDialog& dialog) {
            const SvgOptionPanel& panel = dialog.optionsPanel();
            panel.colorChooser().click();
            panel.crosshairCheckbox().click();
            typeOver(panel.crosshairSizeSpinner(), QStringLiteral("0.5"));
            typeOver(panel.spacingSpinner(), QStringLiteral("3"));
            dialog.okButton().click();
        }));
    EXPECT_EQ(choice.options.getPartSpacingM(), 0.03);
    EXPECT_EQ(choice.componentIds, ids({m_noseCone}));
    EXPECT_TRUE(m_preferences.keys().empty());
    EXPECT_TRUE(m_preferences.childrenNames().empty());
}

TEST_F(SvgOptionsDialogTest, EndsWithoutAnAnswerWhenItsParentGoes)
{
    // The dialog goes with its parent while it is open (dialogs/ModalDialog): no answer.
    ScriptedUserPrompts              prompts;
    auto                             parent = std::make_unique<QWidget>();
    const Request                    asked  = request(ids({m_noseCone}));
    const Gui::Test::NextModalDialog destroy([&parent](QWidget& /*dialog*/) { parent.reset(); });
    EXPECT_FALSE(SvgOptionsDialog::ask(parent.get(), asked, prompts).has_value());
    EXPECT_EQ(parent, nullptr);
    EXPECT_TRUE(destroy.acted());
}

TEST_F(SvgOptionsDialogTest, IsAChildOfItsParentAndModalToTheApplication)
{
    // new SvgOptionsDialog(frame, document, components): modal over its owner.
    ScriptedUserPrompts prompts;
    QWidget             parent;
    const QWidget*      seenParent = nullptr;
    Qt::WindowModality  modality   = Qt::NonModal;
    EXPECT_FALSE(askWith(&parent, request(ids({m_noseCone})), prompts,
                         [&seenParent, &modality](SvgOptionsDialog& dialog) {
                             seenParent = dialog.parentWidget();
                             modality   = dialog.windowModality();
                             dialog.cancelButton().click();
                         })
                     .has_value());
    EXPECT_EQ(seenParent, &parent);
    EXPECT_EQ(modality, Qt::ApplicationModal);
}

TEST_F(SvgOptionsDialogTest, KeepsItsSelectionByIdAcrossAChangeOfTheDesign)
{
    // The dialog holds ids only: a change of the tree and an undo, which replaces every
    // component, leave the selection and what "Select All" selects.
    ScriptedUserPrompts     prompts;
    const std::vector<Uuid> offered  = exportable();
    const std::vector<Uuid> selected = ids({m_boosterTube, m_noseCone});
    const SvgOptionsDialog  dialog(request(selected), prompts);
    m_document->addUndoPosition("Add Body Tube");
    m_stage->addChild(std::make_unique<BodyTube>());
    m_document->undo();
    EXPECT_EQ(dialog.selectedComponentIds(), selected);
    dialog.selectAllButton().click();
    EXPECT_EQ(dialog.selectedComponentIds(), offered);
    dialog.okButton().click();
    EXPECT_TRUE(dialog.isConfirmed());
}

TEST_F(SvgOptionsDialogTest, ARequestWithoutADesignOrPreferencesIsABug)
{
    ScriptedUserPrompts prompts;
    Request             noDocument = request({});
    noDocument.document            = nullptr;
    EXPECT_THROW(SvgOptionsDialog(noDocument, prompts), BugError);
    Request noPreferences     = request({});
    noPreferences.preferences = nullptr;
    EXPECT_THROW(SvgOptionsDialog(noPreferences, prompts), BugError);
}

TEST_F(SvgOptionsDialogTest, TheNoSelectionMessageIsJavasWarning)
{
    // SvgOptionsDialog.java:122-128 and messages.properties:1288-1289.
    const UserPrompts::Message message = SvgOptionsDialog::noSelectionMessage();
    EXPECT_EQ(message.severity, UserPrompts::Severity::WARNING);
    EXPECT_EQ(message.title, QStringLiteral("No Components Selected"));
    EXPECT_EQ(message.lines,
              QStringList{QStringLiteral("Please select at least one component to export.")});
}

}  // namespace

}  // namespace QtRocket::Gui

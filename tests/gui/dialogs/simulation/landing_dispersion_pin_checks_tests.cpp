// The walks of LandingDispersionPinChecks.h, which the exit MonteCarloExitGolden compares
// QtRocket's Monte Carlo dialogs with the landing-dispersion pins by: QtRocket's widgets in the
// form of OpenRocket's walk (monteCarloDialogWalk()) and the pins' entries in the same form
// (monteCarloPinWalk()), on hand-made widgets and entries.

#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <QComboBox>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QString>
#include <QStringList>
#include <QTabWidget>
#include <QVBoxLayout>
#include <QWidget>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "dialogs/simulation/LandingDispersionPinChecks.h"
#include "goldens/SwingEntryPin.h"

namespace QtRocket::Gui
{

namespace
{

using LandingDispersionPinChecks = Gui::Test::GuiTest;
using QtRocket::Test::SwingEntryKind;
using QtRocket::Test::SwingEntryPin;

/// A page of @p tabs titled @p title holding a label @p text.
void addLabelPage(QTabWidget& tabs, const QString& title, const QString& text)
{
    auto* const page   = makeChild<QWidget>(&tabs);
    auto* const layout = makeChild<QVBoxLayout>(page);
    layout->addWidget(makeChild<QLabel>(page, text));
    tabs.addTab(page, title);
}

/// A widget tree of every kind the Monte Carlo dialogs show, in @p root's layout.
void fillWalkedTree(QWidget& root)
{
    auto* const layout = makeChild<QVBoxLayout>(&root);
    auto* const label  = makeChild<QLabel>(&root, QStringLiteral("Dispersed runs:"));
    label->setToolTip(QStringLiteral("Runs"));
    layout->addWidget(label);
    auto* const introduction = makeChild<QLabel>(&root, QStringLiteral("Two\nlines"));
    introduction->setWordWrap(true);
    layout->addWidget(introduction);
    auto* const runs = makeChild<QSpinBox>(&root);
    runs->setRange(2, 1000);
    runs->setValue(500);
    layout->addWidget(runs);
    auto* const seed = makeChild<QLineEdit>(&root, QStringLiteral("-2147483648"));
    seed->setObjectName(QStringLiteral("seedField"));
    layout->addWidget(seed);
    // A seed field's text that is no signed 32-bit integer shows as it is.
    auto* const wideSeed = makeChild<QLineEdit>(&root, QStringLiteral("2147483648"));
    wideSeed->setObjectName(QStringLiteral("seedField"));
    layout->addWidget(wideSeed);
    auto* const combo = makeChild<QComboBox>(&root);
    combo->addItems(QStringList{QStringLiteral("Histogram"), QStringLiteral("Box plot")});
    combo->setCurrentIndex(1);
    layout->addWidget(combo);
    auto* const box     = makeChild<QGroupBox>(&root, QStringLiteral("Selected parameter"));
    auto* const inBox   = makeChild<QVBoxLayout>(box);
    auto* const summary = makeChild<QPlainTextEdit>(box, QStringLiteral("Help"));
    summary->setReadOnly(true);
    inBox->addWidget(summary);
    layout->addWidget(box);
    // A hidden container is left out with its widgets; a hidden button is a hidden line.
    auto* const card = makeChild<QWidget>(&root);
    makeChild<QVBoxLayout>(card)->addWidget(makeChild<QLabel>(card, QStringLiteral("Hidden")));
    card->hide();
    layout->addWidget(card);
    auto* const cached = makeChild<QPushButton>(&root, QStringLiteral("Plot cached analysis"));
    cached->hide();
    layout->addWidget(cached);
    auto* const run = makeChild<QPushButton>(&root, QStringLiteral("Run analysis"));
    run->setEnabled(false);
    layout->addWidget(run);
    auto* const tabs = makeChild<QTabWidget>(&root);
    addLabelPage(*tabs, QStringLiteral("Landing dispersion"), QStringLiteral("Landing body:"));
    addLabelPage(*tabs, QStringLiteral("Flight metrics"), QStringLiteral("Flight branch:"));
    layout->addWidget(tabs);
}

TEST_F(LandingDispersionPinChecks, TheDialogWalkWritesEveryWidgetInThePinsForm)
{
    QWidget root;
    fillWalkedTree(root);
    EXPECT_EQ(Gui::Test::monteCarloDialogWalk(root),
              (std::vector<std::string>{
                  "LABEL Dispersed runs: tip=Runs",
                  "TEXTAREA Two\\nlines readonly",
                  "SPINNER 500",
                  "FIELD <a signed 32-bit seed>",
                  "FIELD 2147483648",
                  "COMBO Box plot items=Histogram|Box plot selected=1",
                  "BORDER Selected parameter",
                  "  TEXTAREA Help readonly",
                  "BUTTON Plot cached analysis hidden",
                  "BUTTON Run analysis disabled",
                  "TABS selected=0",
                  "  TAB Landing dispersion",
                  "    LABEL Landing body:",
                  "  TAB Flight metrics",
                  "    LABEL Flight branch:",
              }));
}

/// An entry of a walk.
[[nodiscard]] SwingEntryPin entry(SwingEntryKind kind, std::optional<std::string> text,
                                  std::optional<std::size_t> parent = std::nullopt)
{
    SwingEntryPin pin;
    pin.kind   = kind;
    pin.text   = std::move(text);
    pin.parent = parent;
    return pin;
}

/// OpenRocket's walk of fillWalkedTree()'s widgets.
[[nodiscard]] std::vector<SwingEntryPin> openRocketsWalk()
{
    SwingEntryPin label        = entry(SwingEntryKind::LABEL, "Dispersed runs:");
    label.tip                  = "Runs";
    SwingEntryPin introduction = entry(SwingEntryKind::TEXTAREA, "Two\nlines");
    introduction.editable      = false;
    SwingEntryPin combo        = entry(SwingEntryKind::COMBO, "Box plot");
    combo.items                = {"Histogram", "Box plot"};
    combo.selectedIndex        = 1;
    SwingEntryPin help         = entry(SwingEntryKind::TEXTAREA, "Help", 6);
    help.editable              = false;
    SwingEntryPin cached       = entry(SwingEntryKind::BUTTON, "Plot cached analysis");
    cached.visible             = false;
    SwingEntryPin run          = entry(SwingEntryKind::BUTTON, "Run analysis");
    run.enabled                = false;
    SwingEntryPin tabs         = entry(SwingEntryKind::TABS, std::nullopt);
    tabs.selectedTab           = 0;
    std::vector<SwingEntryPin> walk;
    walk.push_back(std::move(label));
    walk.push_back(std::move(introduction));
    walk.push_back(entry(SwingEntryKind::SPINNER, "500"));
    walk.push_back(entry(SwingEntryKind::FIELD, std::nullopt));
    walk.push_back(entry(SwingEntryKind::FIELD, "2147483648"));
    walk.push_back(std::move(combo));
    walk.push_back(entry(SwingEntryKind::BORDER, "Selected parameter"));
    walk.push_back(std::move(help));
    walk.push_back(std::move(cached));
    walk.push_back(std::move(run));
    walk.push_back(std::move(tabs));
    walk.push_back(entry(SwingEntryKind::TAB, "Landing dispersion", 10));
    walk.push_back(entry(SwingEntryKind::LABEL, "Landing body:", 11));
    walk.push_back(entry(SwingEntryKind::TAB, "Flight metrics", 10));
    walk.push_back(entry(SwingEntryKind::LABEL, "Flight branch:", 13));
    return walk;
}

TEST_F(LandingDispersionPinChecks, ThePinsWalkIsTheDialogWalksFormIndentedByParent)
{
    QWidget root;
    fillWalkedTree(root);
    // The seed's entry (its random text left out of the pins) shows as the dialog walk's seed.
    EXPECT_EQ(Gui::Test::monteCarloPinWalk(openRocketsWalk(), 3),
              Gui::Test::monteCarloDialogWalk(root));
    // Any other entry shows its own text: the empty seed is no seed then.
    EXPECT_EQ(Gui::Test::monteCarloPinWalk(openRocketsWalk()).at(3), "FIELD");
}

}  // namespace

}  // namespace QtRocket::Gui

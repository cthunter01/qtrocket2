// The dialog of an extension's configurator (OpenRocket's
// AbstractSwingSimulationExtensionConfigurator .configure()) against what the probe
// tools/openrocket-probes/extension-configurators printed of OpenRocket's ("== dialog <extension>":
// the title, the modality, Close as the default button, Escape, resizable, the content), and its
// closing: the pending edits committed, the bindings released. The dialogs open through configure()
// here are answered by NextModalDialog.

#include "QtRocket/gui/dialogs/extension/SimulationExtensionConfiguratorDialog.h"

#include <memory>
#include <string>
#include <vector>

#include <QDialog>
#include <QLineEdit>
#include <QPushButton>
#include <QString>
#include <QTest>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "NextModalDialog.h"
#include "QtRocket/gui/configdialog/ConfigFields.h"
#include "QtRocket/gui/dialogs/extension/AbstractSimulationExtensionConfigurator.h"
#include "QtRocket/gui/dialogs/extension/AirStartConfigurator.h"
#include "QtRocket/gui/dialogs/extension/RollControlConfigurator.h"
#include "QtRocket/gui/dialogs/extension/StopSimulationConfigurator.h"
#include "QtRocket/gui/widgets/UnitSpinBox.h"
#include "QtRocket/gui/widgets/ValueSlider.h"
#include "QtRocket/simulation/extension/SimulationExtension.h"
#include "QtRocket/simulation/extension/SimulationExtensionOutput.h"
#include "QtRocket/simulation/extension/example/AirStart.h"
#include "QtRocket/simulation/extension/example/RollControl.h"
#include "QtRocket/simulation/extension/example/StopSimulation.h"
#include "QtRocket/util/BugError.h"
#include "dialogs/extension/ExtensionConfiguratorTestSupport.h"
#include "dialogs/simulation/SimulationDialogWalk.h"
#include "widgets/WidgetTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using SimulationExtensionConfiguratorDialogTest = Gui::Test::GuiTest;

/// What the probe printed of a configurator's dialog before its Close: "DIALOG title=[...]
/// modality=APPLICATION_MODAL default=Close escape=true resizable=true", then its walk.
struct DialogState
{
    QString                  title;
    bool                     applicationModal = false;
    bool                     closeIsDefault   = false;
    bool                     resizable        = false;
    std::vector<std::string> walk;
    bool                     closed = false;
};

/// Records the shown dialog's state, then clicks Close.
struct RecordAndClose
{
    DialogState* state = nullptr;

    void operator()(QWidget& shown) const
    {
        auto* const dialog = dynamic_cast<SimulationExtensionConfiguratorDialog*>(&shown);
        ASSERT_NE(dialog, nullptr);
        state->title            = dialog->windowTitle();
        state->applicationModal = dialog->windowModality() == Qt::ApplicationModal;
        state->closeIsDefault   = dialog->closeButton().isDefault();
        state->resizable        = dialog->minimumSize() != dialog->maximumSize();
        state->walk             = Gui::Test::dialogWalk(*dialog);
        dialog->closeButton().click();
        state->closed = !dialog->isVisible();
    }
};

/// The state of the dialog configure() of @p configurator shows for @p extension, closed by Close;
/// whether configure() said the configuration changed in @p changed.
[[nodiscard]] DialogState configuredState(
    const AbstractSimulationExtensionConfigurator& configurator,
    const std::shared_ptr<SimulationExtension>& extension, bool& changed)
{
    const Gui::Test::ConfiguratorSimulation simulation;
    QWidget                                 parent;
    DialogState                             state;
    {
        const Gui::Test::NextModalDialog answer(RecordAndClose{.state = &state});
        changed = configurator.configure(extension, simulation.simulation(), &parent);
        EXPECT_TRUE(answer.acted());
    }
    return state;
}

/// Types @p text into the shown dialog's altitude spin box without committing it (a pending
/// edit), then closes the dialog with @p key (Escape) or, without a key, the Close button.
struct TypeAndClose
{
    const char* text   = nullptr;
    bool        escape = false;

    void operator()(QWidget& shown) const
    {
        auto* const dialog = dynamic_cast<SimulationExtensionConfiguratorDialog*>(&shown);
        ASSERT_NE(dialog, nullptr);
        const ConfigFields::NumberWidgets altitude =
            Gui::Test::numberRowOf(*dialog, QStringLiteral("LaunchAltitude"));
        ASSERT_NE(altitude.spinBox, nullptr);
        QLineEdit* const editor = Gui::Test::editorOf(*altitude.spinBox);
        ASSERT_NE(editor, nullptr);
        editor->setText(QString::fromLatin1(text));
        editor->setModified(true);
        if (escape)
        {
            QTest::keyClick(dialog, Qt::Key_Escape);
        }
        else
        {
            dialog->closeButton().click();
        }
    }
};

/// Closes the shown dialog through its window's close button (QWidget::close(), a close event).
struct CloseTheWindow
{
    bool* closed = nullptr;

    void operator()(QWidget& shown) const { *closed = shown.close(); }
};

TEST_F(SimulationExtensionConfiguratorDialogTest, IsOpenRocketsAroundTheAirStartPanel)
{
    // probe: == dialog AirStart: DIALOG title=[Air-start (100 m, 50 m/s)]
    // modality=APPLICATION_MODAL default=Close escape=true resizable=true, the panel, BUTTON
    // [Close]; "config after Close { }".
    const auto        extension = std::make_shared<AirStart>();
    bool              changed   = true;
    const DialogState state     = configuredState(AirStartConfigurator(), extension, changed);
    EXPECT_EQ(state.title, QStringLiteral("Air-start (100 m, 50 m/s)"));
    EXPECT_TRUE(state.applicationModal);
    EXPECT_TRUE(state.closeIsDefault);
    EXPECT_TRUE(state.resizable);
    Gui::Test::expectSameLines(state.walk, std::vector<std::string>{
                                               "LABEL Launch altitude:",
                                               "SPINNER 100",
                                               "LABEL m",
                                               "SLIDER 0..1000 at 100",
                                               "LABEL Launch velocity:",
                                               "SPINNER 50",
                                               "LABEL m/s",
                                               "SLIDER 0..1000 at 333",
                                               "BUTTON Close",
                                           });
    EXPECT_TRUE(state.closed);
    EXPECT_FALSE(changed);
    EXPECT_TRUE(extension->getConfig().keySet().empty());
}

TEST_F(SimulationExtensionConfiguratorDialogTest, IsTitledWithTheExtensionsName)
{
    // probe: == dialog RollControl: title=[Roll Control]; == dialog StopSimulation: title=[Stop
    // Simulation]; each APPLICATION_MODAL with Close as the default button.
    bool              changed = true;
    const DialogState roll =
        configuredState(RollControlConfigurator(), std::make_shared<RollControl>(), changed);
    EXPECT_EQ(roll.title, QStringLiteral("Roll Control"));
    EXPECT_TRUE(roll.applicationModal);
    EXPECT_TRUE(roll.closeIsDefault);
    EXPECT_FALSE(changed);
    const DialogState stop = configuredState(
        StopSimulationConfigurator(),
        std::make_shared<StopSimulation>(SimulationExtensionOutput::quiet()), changed);
    EXPECT_EQ(stop.title, QStringLiteral("Stop Simulation"));
    EXPECT_TRUE(stop.applicationModal);
    EXPECT_TRUE(stop.closeIsDefault);
    EXPECT_FALSE(changed);
}

TEST_F(SimulationExtensionConfiguratorDialogTest, TheTitleStaysWhileTheNameChanges)
{
    const Gui::Test::ConfiguratorSimulation simulation;
    const auto                              extension = std::make_shared<AirStart>();
    const auto dialog = AirStartConfigurator().makeDialog(extension, simulation.simulation());
    EXPECT_TRUE(Gui::Test::enterText(
        *Gui::Test::numberRowOf(*dialog, QStringLiteral("LaunchAltitude")).spinBox, "250"));
    EXPECT_EQ(extension->getName(), "Air-start (250 m, 50 m/s)");
    EXPECT_EQ(dialog->windowTitle(), QStringLiteral("Air-start (100 m, 50 m/s)"));
}

TEST_F(SimulationExtensionConfiguratorDialogTest, CloseCommitsAPendingEdit)
{
    // Java: the spinner commits when its focus goes to the Close button (which a macOS button does
    // not take); here the closing dialog commits it.
    const Gui::Test::ConfiguratorSimulation simulation;
    const auto                              extension = std::make_shared<AirStart>();
    QWidget                                 parent;
    const Gui::Test::NextModalDialog        answer(TypeAndClose{.text = "250", .escape = false});
    EXPECT_TRUE(AirStartConfigurator().configure(extension, simulation.simulation(), &parent));
    EXPECT_TRUE(answer.acted());
    EXPECT_EQ(extension->getLaunchAltitude(), 250.0);
}

TEST_F(SimulationExtensionConfiguratorDialogTest, EscapeClosesItAndCommitsAPendingEdit)
{
    // probe: escape=true (GUIUtil.installEscapeCloseOperation()). The pending edit is committed as
    // the dialog closes.
    const Gui::Test::ConfiguratorSimulation simulation;
    const auto                              extension = std::make_shared<AirStart>();
    QWidget                                 parent;
    const Gui::Test::NextModalDialog        answer(TypeAndClose{.text = "300", .escape = true});
    EXPECT_TRUE(AirStartConfigurator().configure(extension, simulation.simulation(), &parent));
    EXPECT_TRUE(answer.acted());
    EXPECT_EQ(extension->getLaunchAltitude(), 300.0);
}

TEST_F(SimulationExtensionConfiguratorDialogTest, TheWindowsCloseButtonClosesIt)
{
    const Gui::Test::ConfiguratorSimulation simulation;
    QWidget                                 parent;
    bool                                    closed = false;
    const Gui::Test::NextModalDialog        answer(CloseTheWindow{.closed = &closed});
    EXPECT_FALSE(AirStartConfigurator().configure(std::make_shared<AirStart>(),
                                                  simulation.simulation(), &parent));
    EXPECT_TRUE(answer.acted());
    EXPECT_TRUE(closed);
}

TEST_F(SimulationExtensionConfiguratorDialogTest, AClosedDialogWritesNothing)
{
    // Java's close(): GUIUtil.setNullModels() takes the models off the widgets.
    const Gui::Test::ConfiguratorSimulation simulation;
    const auto                              extension = std::make_shared<AirStart>();
    const auto dialog = AirStartConfigurator().makeDialog(extension, simulation.simulation());
    dialog->accept();
    Gui::Test::numberRowOf(*dialog, QStringLiteral("LaunchAltitude")).slider->setValue(500);
    EXPECT_EQ(extension->getLaunchAltitude(), 100.0);
    EXPECT_TRUE(extension->getConfig().keySet().empty());
}

TEST_F(SimulationExtensionConfiguratorDialogTest, HoldsItsExtension)
{
    const Gui::Test::ConfiguratorSimulation simulation;
    auto                                    extension = std::make_shared<AirStart>();
    const std::weak_ptr<AirStart>           held      = extension;
    auto dialog = AirStartConfigurator().makeDialog(extension, simulation.simulation());
    extension.reset();
    EXPECT_FALSE(held.expired());
    EXPECT_EQ(dialog->extension().get(), held.lock().get());
    dialog.reset();
    EXPECT_TRUE(held.expired());
}

TEST_F(SimulationExtensionConfiguratorDialogTest, NeedsAnExtension)
{
    EXPECT_THROW(static_cast<void>(SimulationExtensionConfiguratorDialog(QStringLiteral("Title"),
                                                                         nullptr, nullptr)),
                 BugError);
}

}  // namespace

}  // namespace QtRocket::Gui

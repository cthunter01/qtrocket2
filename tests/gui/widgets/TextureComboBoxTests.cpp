// The texture combo box of a section of the Appearance tab (Java: TextureComboBox, swing
// gui/components/TextureComboBox.java): its items and current item, the user's choices (a re-chosen
// item written again), the selection following the model, the hover preview over the closed combo
// box and over the open list, and the wheel. OpenRocket has no test of it; the items and the
// previews are pinned from tools/openrocket-probes/decal-model ("== example items").

#include "QtRocket/gui/widgets/TextureComboBox.h"

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <QAbstractItemView>
#include <QApplication>
#include <QEnterEvent>
#include <QEvent>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QModelIndex>
#include <QMouseEvent>
#include <QPoint>
#include <QPointF>
#include <QRect>
#include <QString>
#include <QStringList>
#include <QVBoxLayout>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/binding/AppearanceEditing.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/widgets/DecalListModel.h"
#include "QtRocket/gui/widgets/DecalPreviewPopup.h"
#include "QtRocket/rocket/ComponentChangeEvent.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Signal.h"
#include "RecordingGuardHook.h"
#include "SimulationRunTestSupport.h"
#include "binding/BindingTestSupport.h"
#include "widgets/DecalTestSupport.h"
#include "widgets/WidgetTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using TextureComboBoxTest = Test::GuiTest;
using Side                = AppearanceEditing::Side;
using Test::AppearanceSection;
using Test::componentNamed;
using Test::ExampleDesign;
using Test::itemTexts;
using Test::OffscreenPopupWarnings;
using Test::outsideImageOf;
using Test::RecordingGuardHook;
using Test::RocketEventRecorder;
using Test::showActive;
using Test::turnWheel;

/// The texture combo box of the body tube of "A simple model rocket" (and of the nose cone, a
/// second selected component), in a window of its own.
struct ComboWindow
{
    ExampleDesign                   example{ExampleDesign::kSimpleModelRocket};
    RocketComponent&                tube{componentNamed(example.document(), "Body tube")};
    RocketComponent&                nose{componentNamed(example.document(), "Nose cone")};
    std::array<RocketComponent*, 1> others{&nose};
    AppearanceSection               section{tube, others};
    QWidget                         window;
    TextureComboBox* combo{makeChild<TextureComboBox>(&window, example.document(),
                                                      section.selection(), Side::OUTSIDE)};

    ComboWindow()
    {
        auto* layout = makeChild<QVBoxLayout>(&window);
        layout->addWidget(combo);
        layout->addStretch(1);
        layout->activate();
    }
};

/// Sends @p widget the pointer's entry at its middle, as the platform does.
void enter(QWidget& widget)
{
    const QPointF local(widget.width() / 2.0, widget.height() / 2.0);
    QEnterEvent   event(local, local, widget.mapToGlobal(local));
    QApplication::sendEvent(&widget, &event);
}

/// Sends @p widget a move of the pointer to @p local without a button, as the platform does to a
/// widget that tracks the mouse. (Not QTest::mouseMove(), which moves the test process's pointer:
/// a window that a later test shows under it would get the pointer's entry.)
void moveOver(QWidget& widget, const QPoint& local)
{
    const QPointF position(local);
    QMouseEvent   event(QEvent::MouseMove, position, widget.mapToGlobal(position), Qt::NoButton,
                        Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(&widget, &event);
}

/// Sends @p widget the pointer's leaving.
void leave(QWidget& widget)
{
    QEvent event(QEvent::Leave);
    QApplication::sendEvent(&widget, &event);
}

TEST_F(TextureComboBoxTest, ShowsTheModelsItemsAndItsSelectedItem)
{
    // Probe "== example items": the body tube's section selects decals/BodyStripe.png.
    const ComboWindow      shown;
    const TextureComboBox& combo = *shown.combo;
    EXPECT_EQ(itemTexts(*combo.model()),
              (QStringList{QStringLiteral("<none>"), QStringLiteral("decals/BodyStripe.png"),
                           QStringLiteral("decals/TailStripe.png")}));
    EXPECT_EQ(combo.model(), &combo.decalModel());
    EXPECT_EQ(combo.decalModel().parent(), &combo);
    EXPECT_EQ(combo.currentIndex(), 1);
    EXPECT_EQ(combo.currentText(), QStringLiteral("decals/BodyStripe.png"));
    EXPECT_EQ(combo.maxVisibleItems(), TextureComboBox::kMaximumRowCount);
    EXPECT_EQ(TextureComboBox::kMaximumRowCount, 20);
    EXPECT_FALSE(combo.isEditable());
    EXPECT_FALSE(combo.previewPopup().isVisible());
}

TEST_F(TextureComboBoxTest, AChoiceOfTheUsersSetsTheImageOnEverySelectedComponent)
{
    const ComboWindow shown;
    TextureComboBox&  combo = *shown.combo;
    combo.setCurrentIndex(2);
    Q_EMIT combo.activated(2);
    EXPECT_EQ(outsideImageOf(shown.tube), std::optional<std::string>("decals/TailStripe.png"));
    EXPECT_EQ(outsideImageOf(shown.nose), std::optional<std::string>("decals/TailStripe.png"));
    EXPECT_EQ(combo.currentIndex(), 2);
    combo.setCurrentIndex(0);
    Q_EMIT combo.activated(0);
    EXPECT_EQ(outsideImageOf(shown.tube), std::nullopt);
    EXPECT_EQ(outsideImageOf(shown.nose), std::nullopt);
    EXPECT_EQ(combo.currentIndex(), 0);
}

TEST_F(TextureComboBoxTest, ReChoosingTheCurrentItemWritesItAgain)
{
    // Java's handleSelectionChange(): the model is set again for the item it shows.
    const ComboWindow         shown;
    TextureComboBox&          combo = *shown.combo;
    const RocketEventRecorder events(shown.example.document().getRocket());
    Q_EMIT combo.activated(1);
    EXPECT_EQ(events.types(), std::vector<int>{ComponentChangeEvent::kNonFunctionalChange});
    EXPECT_EQ(outsideImageOf(shown.nose), std::optional<std::string>("decals/BodyStripe.png"));
    EXPECT_EQ(combo.currentIndex(), 1);
}

TEST_F(TextureComboBoxTest, FollowsTheSectionAndTheDocument)
{
    const ComboWindow      shown;
    const TextureComboBox& combo = *shown.combo;
    shown.section.editing().setImage(Side::OUTSIDE, "decals/TailStripe.png");
    EXPECT_EQ(combo.currentIndex(), 2);
    OpenRocketDocument& document = shown.example.document();
    ASSERT_TRUE(document.removeDecal(document.findDecalImage("decals/TailStripe.png").get()));
    EXPECT_EQ(itemTexts(*combo.model()),
              (QStringList{QStringLiteral("<none>"), QStringLiteral("decals/BodyStripe.png")}));
    EXPECT_EQ(combo.currentIndex(), 0);
}

TEST_F(TextureComboBoxTest, ChoicesDoNothingOnceTheTabsModelHasGone)
{
    ComboWindow      shown;
    TextureComboBox& combo = *shown.combo;
    shown.section.destroyModel();
    combo.setCurrentIndex(2);
    Q_EMIT combo.activated(2);
    EXPECT_EQ(outsideImageOf(shown.tube), std::optional<std::string>("decals/BodyStripe.png"));
    // It shows again what the model kept.
    EXPECT_EQ(combo.currentIndex(), 1);
}

/// A listener of @p rocket's events that fails on every event, connected while it lives.
struct BrokenRocketListener
{
    explicit BrokenRocketListener(Rocket& rocket)
      : connection(rocket.addComponentChangeListener(
            [](const ComponentChangeEvent& /*event*/) { bug("a broken listener"); }))
    {
    }

    ComponentChangeSignal::ScopedConnection connection;
};

TEST_F(TextureComboBoxTest, ACoreErrorOfAChoiceIsReported)
{
    // The choice writes into the core through Guard, as EnumComboBox's: the error is reported
    // (never let out of the event handler) and the combo box shows the model's item again.
    const ComboWindow          shown;
    TextureComboBox&           combo = *shown.combo;
    const RecordingGuardHook   hook;
    const BrokenRocketListener broken(shown.example.document().getRocket());
    combo.setObjectName(QStringLiteral("textureDropDown"));
    combo.setCurrentIndex(2);
    Q_EMIT combo.activated(2);
    ASSERT_EQ(hook.failures().size(), 1U);
    EXPECT_EQ(hook.failures().front().context, QStringLiteral("textureDropDown"));
    EXPECT_EQ(combo.currentIndex(), combo.decalModel().selectedRow());
}

TEST_F(TextureComboBoxTest, PointerOverTheClosedComboShowsTheCurrentItemsPreview)
{
    ComboWindow      shown;
    TextureComboBox& combo = *shown.combo;
    ASSERT_TRUE(showActive(shown.window));
    const DecalPreviewPopup&     preview = combo.previewPopup();
    const OffscreenPopupWarnings warnings;

    enter(combo);
    ASSERT_TRUE(preview.isVisible());
    EXPECT_EQ(preview.pos(), combo.mapToGlobal(QPoint(combo.width() + 8, 0)));
    EXPECT_EQ(preview.titleLabel().text(), QStringLiteral("decals/BodyStripe.png"));
    // OpenRocket bug 100: "(outside)" after the name (Java shows the name alone).
    EXPECT_EQ(preview.usageArea().text(), QStringLiteral("- Body tube (outside)"));

    // A move over it shows the current item again, also after a choice.
    combo.setCurrentIndex(0);
    Q_EMIT combo.activated(0);
    moveOver(combo, QPoint(combo.width() / 2, combo.height() / 2));
    EXPECT_TRUE(preview.isVisible());
    EXPECT_EQ(preview.titleLabel().text(), QStringLiteral("No texture applied (solid color only)"));

    leave(combo);
    EXPECT_FALSE(preview.isVisible());
}

TEST_F(TextureComboBoxTest, DisabledComboShowsItsPreviewOnTheEntryToo)
{
    ComboWindow      shown;
    TextureComboBox& combo = *shown.combo;
    ASSERT_TRUE(showActive(shown.window));
    const OffscreenPopupWarnings warnings;
    combo.setEnabled(false);
    enter(combo);
    EXPECT_TRUE(combo.previewPopup().isVisible());
    leave(combo);
    EXPECT_FALSE(combo.previewPopup().isVisible());
}

TEST_F(TextureComboBoxTest, PointerOverTheOpenListShowsTheItemsPreview)
{
    ComboWindow      shown;
    TextureComboBox& combo = *shown.combo;
    ASSERT_TRUE(showActive(shown.window));
    const DecalPreviewPopup& preview = combo.previewPopup();
    {
        const OffscreenPopupWarnings warnings;
        combo.showPopup();
        const QAbstractItemView& list = *combo.view();
        ASSERT_TRUE(list.isVisible());
        const QRect row = list.visualRect(combo.model()->index(2, 0));
        moveOver(*list.viewport(), row.center());
        ASSERT_TRUE(preview.isVisible());
        EXPECT_EQ(preview.titleLabel().text(), QStringLiteral("decals/TailStripe.png"));
        EXPECT_EQ(preview.pos(),
                  list.viewport()->mapToGlobal(QPoint(row.x() + row.width() + 8, row.y())));
        // The pointer leaving the list hides it; the combo box's own leaving keeps the list's.
        leave(*list.viewport());
        EXPECT_FALSE(preview.isVisible());
        combo.showRowPreview(0);
        EXPECT_EQ(preview.titleLabel().text(),
                  QStringLiteral("No texture applied (solid color only)"));
        leave(combo);
        EXPECT_TRUE(preview.isVisible());
        // Closing the list hides it.
        combo.hidePopup();
        EXPECT_FALSE(list.isVisible());
        EXPECT_FALSE(preview.isVisible());
    }
}

TEST_F(TextureComboBoxTest, HidingTheComboHidesItsPreview)
{
    ComboWindow      shown;
    TextureComboBox& combo = *shown.combo;
    ASSERT_TRUE(showActive(shown.window));
    const OffscreenPopupWarnings warnings;
    combo.showSelectedPreview();
    ASSERT_TRUE(combo.previewPopup().isVisible());
    combo.hide();
    EXPECT_FALSE(combo.previewPopup().isVisible());
}

TEST_F(TextureComboBoxTest, WheelChoosesOnlyWithTheFocus)
{
    // EnumComboBox's rule (the class comment's deviation): without the focus the turn goes on to
    // the widgets around it.
    ComboWindow      shown;
    TextureComboBox& combo = *shown.combo;
    auto*            other = makeChild<QLineEdit>(&shown.window);
    shown.window.layout()->addWidget(other);
    ASSERT_TRUE(showActive(shown.window));
    other->setFocus();
    ASSERT_FALSE(combo.hasFocus());
    EXPECT_FALSE(turnWheel(combo, -120));
    EXPECT_EQ(combo.currentIndex(), 1);
    EXPECT_EQ(outsideImageOf(shown.tube), std::optional<std::string>("decals/BodyStripe.png"));
    combo.setFocus();
    ASSERT_TRUE(combo.hasFocus());
    EXPECT_TRUE(turnWheel(combo, -120));
    EXPECT_EQ(combo.currentIndex(), 2);
    EXPECT_EQ(outsideImageOf(shown.tube), std::optional<std::string>("decals/TailStripe.png"));
}

}  // namespace

}  // namespace QtRocket::Gui

// A component tree to pick components from (Java: SelectableComponentTree with its renderer and
// ToggleTreeSelectionModel), without the design tree's drag and drop (OpenRocket bug 134).
//
// Expectations marked "probe" are OpenRocket's own results, printed by the Java probe
// tools/openrocket-probes/shared-widgets (SharedWidgetsProbe, its expected.txt, TREE lines), over
// the same design: a new rocket's stage with a nose cone and a body tube holding a fin set, and a
// booster stage with a body tube, inactive in the selected configuration; the Rocket, the nose
// cone, the body tube, the fin set and the booster's tube offered, the two stages not.

#include "QtRocket/gui/tree/SelectableComponentTreeView.h"

#include <memory>
#include <string>
#include <vector>

#include <QAbstractItemModel>
#include <QAbstractItemView>
#include <QColor>
#include <QCoreApplication>
#include <QDrag>
#include <QEvent>
#include <QIcon>
#include <QModelIndex>
#include <QObject>
#include <QPalette>
#include <QPoint>
#include <QString>
#include <QStyle>
#include <QStyleOptionViewItem>
#include <QTest>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/gui/tree/ComponentMimeData.h"
#include "QtRocket/gui/tree/ComponentTreeDelegate.h"
#include "QtRocket/gui/tree/ComponentTreeModel.h"
#include "QtRocket/gui/tree/ComponentTreeView.h"
#include "QtRocket/gui/util/Icons.h"
#include "QtRocket/gui/util/ThemeColors.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/ComponentChangeEvent.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/TrapezoidFinSet.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/ModId.h"
#include "QtRocket/util/Uuid.h"
#include "tree/TreeViewMouse.h"

namespace QtRocket::Gui
{

namespace
{

using Cell  = ComponentTreeDelegate::Cell;
using Names = std::vector<std::string>;

/// The probe's design, its view and what it offers.
class SelectableComponentTreeViewTest : public Gui::Test::GuiTest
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
        m_booster  = &r.addChild(std::make_unique<AxialStage>());
        m_booster->setName("Booster");
        m_boosterTube = &m_booster->addChild(std::make_unique<BodyTube>());
        m_boosterTube->setName("Booster tube");
        r.getSelectedConfiguration().setStageActive(m_booster->getStageNumber(), false);
        r.fireComponentChangeEvent(ComponentChangeEvent::kAeromassChange |
                                   ComponentChangeEvent::kMotorChange |
                                   ComponentChangeEvent::kTreeChangeChildren);
        makeView({m_fins->getId(), m_stage->getId(), m_noseCone->getId()});
    }

    void TearDown() override
    {
        m_view = nullptr;
        m_document.reset();
        Gui::Test::GuiTest::TearDown();
    }

    /// A view of the design offering the probe's components, @p initial selected.
    void makeView(const std::vector<Uuid>& initial)
    {
        m_view = nullptr;
        m_view = std::make_unique<SelectableComponentTreeView>(
            *m_document, m_preferences,
            std::vector<Uuid>{rocket().getId(), m_noseCone->getId(), m_bodyTube->getId(),
                              m_fins->getId(), m_boosterTube->getId()},
            initial);
    }

    /// Shows the view at a size that holds every row.
    void show()
    {
        m_view->resize(320, 480);
        m_view->show();
        QCoreApplication::processEvents();
    }

    [[nodiscard]] Rocket& rocket() const { return m_document->getRocket(); }

    [[nodiscard]] QModelIndex row(const RocketComponent& component) const
    {
        return m_view->rowOf(component.getId());
    }

    /// The middle of the row of @p component in the viewport.
    [[nodiscard]] QPoint center(const RocketComponent& component) const
    {
        return m_view->visualRect(row(component)).center();
    }

    void click(const RocketComponent& component, Qt::KeyboardModifiers modifiers = {})
    {
        QTest::mouseClick(m_view->viewport(), Qt::LeftButton, modifiers, center(component));
    }

    /// The ids of @p components, in their order.
    [[nodiscard]] static std::vector<Uuid> ids(
        const std::vector<const RocketComponent*>& components)
    {
        std::vector<Uuid> result;
        result.reserve(components.size());
        for (const RocketComponent* component : components)
        {
            result.push_back(component->getId());
        }
        return result;
    }

    /// The names of the selected components, in the view's order.
    [[nodiscard]] Names selectedNames() const
    {
        Names names;
        for (const Uuid& id : m_view->selectedComponentIds())
        {
            const RocketComponent* const component = rocket().findComponent(id);
            names.push_back(component != nullptr ? component->getName() : "<gone>");
        }
        return names;
    }

    /// The parts of the row of @p component as the view draws them (QTreeView::drawRow()'s
    /// option: not enabled for an item that is not).
    [[nodiscard]] Cell cell(const RocketComponent& component) const
    {
        const QModelIndex    index = row(component);
        QStyleOptionViewItem option;
        option.initFrom(m_view.get());
        option.widget = m_view.get();
        option.rect   = m_view->visualRect(index);
        option.state |= QStyle::State_Enabled;
        option.state.setFlag(QStyle::State_Enabled, index.flags().testFlag(Qt::ItemIsEnabled));
        const auto* const delegate =
            qobject_cast<const ComponentTreeDelegate*>(m_view->itemDelegateForIndex(index));
        return delegate != nullptr ? delegate->cell(option, index) : Cell{};
    }

    [[nodiscard]] QColor themeColor(ThemeColors::Key key) const
    {
        return ThemeColors::color(key, m_view->palette());
    }

    std::unique_ptr<OpenRocketDocument>          m_document;
    InMemoryPreferences                          m_preferences;
    RocketComponent*                             m_stage       = nullptr;
    RocketComponent*                             m_noseCone    = nullptr;
    RocketComponent*                             m_bodyTube    = nullptr;
    RocketComponent*                             m_fins        = nullptr;
    RocketComponent*                             m_booster     = nullptr;
    RocketComponent*                             m_boosterTube = nullptr;
    std::unique_ptr<SelectableComponentTreeView> m_view;
};

TEST_F(SelectableComponentTreeViewTest, HasTheDesignTreesLookExpanded)
{
    // probe: TREE initial selection: ... rows=7; toggleClickCount=0.
    EXPECT_EQ(m_view->objectName(), QStringLiteral("componentTree"));
    EXPECT_TRUE(m_view->isHeaderHidden());
    EXPECT_FALSE(m_view->rootIsDecorated());
    EXPECT_EQ(m_view->indentation(), ComponentTreeView::kIndentation);
    EXPECT_FALSE(m_view->expandsOnDoubleClick());
    EXPECT_EQ(m_view->selectionMode(), QAbstractItemView::MultiSelection);
    EXPECT_EQ(m_view->editTriggers(), QAbstractItemView::NoEditTriggers);
    EXPECT_NE(qobject_cast<const ComponentTreeDelegate*>(m_view->itemDelegate()), nullptr);
    EXPECT_TRUE(m_view->isExpanded(row(rocket())));
    EXPECT_TRUE(m_view->isExpanded(row(*m_stage)));
    EXPECT_TRUE(m_view->isExpanded(row(*m_bodyTube)));
    EXPECT_TRUE(m_view->isExpanded(row(*m_booster)));
    EXPECT_EQ(m_view->model()->rowCount(row(*m_stage)), 2);
    EXPECT_THROW(m_view->setModel(nullptr), BugError);
}

TEST_F(SelectableComponentTreeViewTest, StartsWithTheOfferedComponentsOfTheInitialSelection)
{
    // probe: TREE initial selection: [Trapezoidal Fin Set, Nose Cone] (of fins, Sustainer, nose).
    EXPECT_EQ(selectedNames(), (Names{"Trapezoidal Fin Set", "Nose Cone"}));
}

TEST_F(SelectableComponentTreeViewTest, OffersOnlyTheComponentsGiven)
{
    EXPECT_TRUE(m_view->isOffered(rocket().getId()));
    EXPECT_TRUE(m_view->isOffered(m_noseCone->getId()));
    EXPECT_TRUE(m_view->isOffered(m_boosterTube->getId()));
    EXPECT_FALSE(m_view->isOffered(m_stage->getId()));
    EXPECT_FALSE(m_view->isOffered(m_booster->getId()));
    EXPECT_FALSE(m_view->isOffered(Uuid::random()));
    const Qt::ItemFlags stage = row(*m_stage).flags();
    EXPECT_FALSE(stage.testFlag(Qt::ItemIsEnabled));
    EXPECT_FALSE(stage.testFlag(Qt::ItemIsSelectable));
    const Qt::ItemFlags nose = row(*m_noseCone).flags();
    EXPECT_TRUE(nose.testFlag(Qt::ItemIsEnabled));
    EXPECT_TRUE(nose.testFlag(Qt::ItemIsSelectable));
}

TEST_F(SelectableComponentTreeViewTest, AClickTogglesAnOfferedRow)
{
    // probe (drag and drop off): click Body tube: [Body Tube]; click Nose cone: [Body Tube, Nose
    // Cone]; double-click Body tube: rows [Nose Cone, Body Tube]; Ctrl+click Body tube: rows [Nose
    // Cone]; click Sustainer: rows [Nose Cone].
    makeView({});
    show();
    click(*m_bodyTube);
    EXPECT_EQ(selectedNames(), (Names{"Body Tube"}));
    click(*m_noseCone);
    EXPECT_EQ(selectedNames(), (Names{"Body Tube", "Nose Cone"}));
    // Each press of the double-click toggles the row: it was selected, it is selected again (the
    // last one selected).
    Gui::Test::doubleClickAt(*m_view->viewport(), center(*m_bodyTube));
    EXPECT_EQ(selectedNames(), (Names{"Nose Cone", "Body Tube"}));
    click(*m_bodyTube, Qt::ControlModifier);
    EXPECT_EQ(selectedNames(), (Names{"Nose Cone"}));
    click(*m_stage);
    EXPECT_EQ(selectedNames(), (Names{"Nose Cone"}));
    // A double-click on a row not selected leaves it so.
    Gui::Test::doubleClickAt(*m_view->viewport(), center(*m_fins));
    EXPECT_EQ(selectedNames(), (Names{"Nose Cone"}));
}

TEST_F(SelectableComponentTreeViewTest, ShiftAndAClickTogglesTheRowAlone)
{
    // probe: Shift+click Trapezoidal fin set: rows [Body Tube, Trapezoidal Fin Set] (the range from
    // the last row clicked, in place of the selection). QtRocket toggles the row (a deviation).
    makeView({});
    show();
    click(*m_bodyTube);
    click(*m_noseCone);
    click(*m_bodyTube);
    click(*m_fins, Qt::ShiftModifier);
    EXPECT_EQ(selectedNames(), (Names{"Nose Cone", "Trapezoidal Fin Set"}));
}

TEST_F(SelectableComponentTreeViewTest, SelectAllSelectsEveryOfferedRowButTheRocket)
{
    // probe: Ctrl+A, setSelectionInterval(1, rows): rows [Sustainer, Nose Cone, Body Tube,
    // Trapezoidal Fin Set, Booster, Booster tube]: the stages, which are not offered, too (a
    // deviation: QtRocket's selection takes no disabled row).
    QTest::keyClick(m_view.get(), Qt::Key_A, Qt::ControlModifier);
    EXPECT_EQ(selectedNames(),
              (Names{"Nose Cone", "Body Tube", "Trapezoidal Fin Set", "Booster tube"}));
}

TEST_F(SelectableComponentTreeViewTest, SetSelectedComponentIdsSelectsTheIdsInTheirOrder)
{
    // DefaultTreeSelectionModel.setSelectionPaths(), as SvgOptionsDialog.selectAllComponents()
    // calls it (SvgOptionsDialog.java:235-238): the paths given, in their order, the Rocket's too
    // (unlike Ctrl+A).
    makeView({});
    m_view->setSelectedComponentIds(ids({m_boosterTube, &rocket(), m_noseCone}));
    EXPECT_EQ(selectedNames(), (Names{"Booster tube", "Rocket", "Nose Cone"}));
    EXPECT_EQ(m_view->selectedComponentIds(), ids({m_boosterTube, &rocket(), m_noseCone}));
    // An id given twice counts once, where it comes first.
    m_view->setSelectedComponentIds(ids({m_fins, m_bodyTube, m_fins}));
    EXPECT_EQ(selectedNames(), (Names{"Trapezoidal Fin Set", "Body Tube"}));
}

TEST_F(SelectableComponentTreeViewTest, SetSelectedComponentIdsLeavesOutWhatIsNotOffered)
{
    // ToggleTreeSelectionModel's disabled paths: the two stages are not offered. An id of no
    // component of the tree selects nothing either.
    makeView({});
    m_view->setSelectedComponentIds(
        {m_stage->getId(), m_fins->getId(), Uuid::random(), m_booster->getId(), rocket().getId()});
    EXPECT_EQ(selectedNames(), (Names{"Trapezoidal Fin Set", "Rocket"}));
    m_view->setSelectedComponentIds(ids({m_stage, m_booster}));
    EXPECT_EQ(selectedNames(), Names{});
}

TEST_F(SelectableComponentTreeViewTest, SetSelectedComponentIdsReplacesTheSelection)
{
    // In place of the selection, also the rows clicked before; none of them clears it
    // (clearSelection(), SvgOptionsDialog.java:243-245).
    show();
    EXPECT_EQ(selectedNames(), (Names{"Trapezoidal Fin Set", "Nose Cone"}));
    click(*m_bodyTube);
    EXPECT_EQ(selectedNames(), (Names{"Trapezoidal Fin Set", "Nose Cone", "Body Tube"}));
    m_view->setSelectedComponentIds(ids({m_boosterTube, m_bodyTube}));
    EXPECT_EQ(selectedNames(), (Names{"Booster tube", "Body Tube"}));
    m_view->setSelectedComponentIds({});
    EXPECT_EQ(selectedNames(), Names{});
    EXPECT_TRUE(m_view->selectedComponentIds().empty());
    // A click toggles a row of the new selection as any other.
    m_view->setSelectedComponentIds(ids({m_noseCone, m_fins}));
    click(*m_noseCone);
    EXPECT_EQ(selectedNames(), Names{"Trapezoidal Fin Set"});
}

TEST_F(SelectableComponentTreeViewTest, SetSelectedComponentIdsWorksAfterAModelReset)
{
    // The view keeps ids only: after a change of the tree and an undo (each a reset of the model,
    // the undo with every component replaced) the ids still name their rows, and the selection
    // set then survives the next reset in its order.
    show();
    const std::vector<Uuid> chosen = ids({m_boosterTube, &rocket(), m_fins});
    const Uuid              stage  = m_stage->getId();
    m_document->addUndoPosition("Add Body Tube");
    m_stage->addChild(std::make_unique<BodyTube>());
    m_document->undo();
    m_view->setSelectedComponentIds(chosen);
    EXPECT_EQ(m_view->selectedComponentIds(), chosen);
    EXPECT_EQ(selectedNames(), (Names{"Booster tube", "Rocket", "Trapezoidal Fin Set"}));
    // The stage is still not offered.
    m_view->setSelectedComponentIds({stage, chosen[2]});
    EXPECT_EQ(selectedNames(), Names{"Trapezoidal Fin Set"});
    m_view->setSelectedComponentIds(chosen);
    m_document->redo();
    EXPECT_EQ(m_view->selectedComponentIds(), chosen);
}

TEST_F(SelectableComponentTreeViewTest, DrawsTheComponentsNotOfferedDisabled)
{
    // probe: TREE row Sustainer: enabled=false, italic, fg #808080 (TEXT_DISABLED), its icon an
    // ImageIcon (greyed); Booster: the same, its markers' icon ComponentTreeRenderer$1 (unchanged);
    // Booster tube: italic=false fg=#404040 (VISIBILITY_HIDDEN_FOREGROUND: an inactive stage);
    // Nose Cone: italic=false, the text colour.
    show();
    const Cell stage = cell(*m_stage);
    EXPECT_TRUE(stage.font.italic());
    EXPECT_EQ(stage.textColor, themeColor(ThemeColors::Key::TEXT_DISABLED));
    EXPECT_EQ(stage.iconMode, QIcon::Disabled);

    const Cell booster = cell(*m_booster);
    EXPECT_TRUE(booster.font.italic());
    EXPECT_EQ(booster.textColor, themeColor(ThemeColors::Key::TEXT_DISABLED));
    EXPECT_EQ(booster.iconMode, QIcon::Disabled);
    ASSERT_EQ(booster.markers.size(), 1U);
    EXPECT_EQ(booster.markers.front().first, Icons::Id::COMPONENT_DISABLED);
    EXPECT_EQ(booster.markerMode, QIcon::Normal);

    const Cell boosterTube = cell(*m_boosterTube);
    EXPECT_FALSE(boosterTube.font.italic());
    EXPECT_EQ(boosterTube.textColor, themeColor(ThemeColors::Key::VISIBILITY_HIDDEN_FOREGROUND));
    EXPECT_EQ(boosterTube.iconMode, QIcon::Normal);

    const Cell nose = cell(*m_noseCone);
    EXPECT_FALSE(nose.font.italic());
    EXPECT_EQ(nose.iconMode, QIcon::Normal);
    EXPECT_NE(nose.textColor, themeColor(ThemeColors::Key::TEXT_DISABLED));
}

TEST_F(SelectableComponentTreeViewTest, ShowsTheDesignTreesTooltips)
{
    // ComponentTreeRenderer's tooltips: a row's own, or the selection's when the hovered row is
    // one of several selected (the fin set and the nose cone, in that order).
    const ComponentTreeModel& model = m_view->componentModel();
    const QString             tip   = ComponentTreeDelegate::toolTip(*m_view, row(*m_boosterTube));
    EXPECT_FALSE(tip.isEmpty());
    EXPECT_EQ(tip, model.toolTip(model.indexOf(*m_boosterTube), {}));
    EXPECT_EQ(ComponentTreeDelegate::toolTip(*m_view, row(*m_noseCone)),
              model.toolTip(model.indexOf(*m_noseCone),
                            {model.indexOf(*m_fins), model.indexOf(*m_noseCone)}));
    EXPECT_NE(ComponentTreeDelegate::toolTip(*m_view, row(*m_noseCone)),
              model.toolTip(model.indexOf(*m_noseCone), {}));
}

TEST_F(SelectableComponentTreeViewTest, KeepsItsSelectionByIdAcrossChangesOfTheTree)
{
    // A change of the tree resets the model (ComponentTreeModel); an undo replaces every
    // component. The selection is the same ids, in their order.
    // The fixture's pointers do not survive the undo: the ids do.
    show();
    const std::vector<Uuid> selected = ids({m_fins, m_noseCone});
    const Uuid              tube     = m_bodyTube->getId();
    m_document->addUndoPosition("Add Body Tube");
    m_stage->addChild(std::make_unique<BodyTube>());
    EXPECT_EQ(m_view->selectedComponentIds(), selected);
    EXPECT_TRUE(m_view->isExpanded(m_view->rowOf(tube)));
    m_document->undo();
    EXPECT_EQ(m_view->selectedComponentIds(), selected);
    EXPECT_EQ(selectedNames(), (Names{"Trapezoidal Fin Set", "Nose Cone"}));
    ASSERT_TRUE(m_view->rowOf(tube).isValid());
    EXPECT_TRUE(m_view->isExpanded(m_view->rowOf(tube)));
}

// OpenRocket bug 134: the chooser's tree had the design tree's drag and drop, so that a drag in
// it moved the design's components.
TEST_F(SelectableComponentTreeViewTest, ADragMovesNothing)
{
    // probe: TREE dragEnabled=true dropMode=INSERT transferHandler=ComponentTreeTransferHandler.
    EXPECT_FALSE(m_view->dragEnabled());
    EXPECT_FALSE(m_view->acceptDrops());
    EXPECT_EQ(m_view->dragDropMode(), QAbstractItemView::NoDragDrop);
    EXPECT_FALSE(row(*m_bodyTube).flags().testFlag(Qt::ItemIsDragEnabled));
    EXPECT_FALSE(row(*m_bodyTube).flags().testFlag(Qt::ItemIsDropEnabled));

    makeView({});
    show();
    const ModId    tree     = rocket().getTreeModId();
    QWidget* const viewport = m_view->viewport();
    const QPoint   start    = center(*m_bodyTube);
    QTest::mousePress(viewport, Qt::LeftButton, {}, start);
    QTest::mouseMove(viewport, start + QPoint(0, 40));
    QTest::mouseMove(viewport, center(*m_boosterTube));
    EXPECT_EQ(m_view->findChild<QDrag*>(), nullptr);
    QTest::mouseRelease(viewport, Qt::LeftButton, {}, center(*m_boosterTube));
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    EXPECT_EQ(rocket().getTreeModId(), tree);
    EXPECT_EQ(m_bodyTube->getParent(), m_stage);
    // The press toggled the body tube; the drag selected nothing more (no drag selection).
    EXPECT_EQ(selectedNames(), (Names{"Body Tube"}));
}

TEST_F(SelectableComponentTreeViewTest, ADropOfTheDesignsComponentsIsRefused)
{
    // What the design window's tree drags (its components), dropped on the chooser: refused, as
    // the drag over it, where the design tree's model would move the fin set into the booster's
    // tube; the model, a proxy of the tree's, refuses it too.
    show();
    const ModId             tree = rocket().getTreeModId();
    const ComponentMimeData data(*m_document, {m_fins->getId()});
    ASSERT_TRUE(m_view->componentModel().canDropMimeData(
        &data, Qt::MoveAction, -1, -1, m_view->componentModel().indexOf(*m_boosterTube)));
    const Gui::Test::ViewDrop drop =
        Gui::Test::dropAt(*m_view->viewport(), data, center(*m_boosterTube), Qt::ShiftModifier);
    EXPECT_FALSE(drop.moveAccepted);
    EXPECT_FALSE(drop.dropAccepted);
    EXPECT_FALSE(
        m_view->model()->canDropMimeData(&data, Qt::MoveAction, -1, -1, row(*m_boosterTube)));
    EXPECT_EQ(rocket().getTreeModId(), tree);
    EXPECT_EQ(m_fins->getParent(), m_bodyTube);
}

}  // namespace

}  // namespace QtRocket::Gui

// The delegate of a table's numbers in a unit (Java: DoubleCellEditor, a JSpinner over a
// DoubleModel), shared by the wind levels' table, the fin points' table and the optimizer's Minimum
// and Maximum cells. Those tables' own tests (MultiLevelWindTableViewTests.cpp,
// FreeformFinSetConfigTests.cpp) check it in place.

#include "QtRocket/gui/widgets/DoubleCellDelegate.h"

#include <memory>
#include <vector>

#include <QAbstractItemDelegate>
#include <QCoreApplication>
#include <QEvent>
#include <QKeyEvent>
#include <QLineEdit>
#include <QModelIndex>
#include <QObject>
#include <QSignalSpy>
#include <QStandardItemModel>
#include <QString>
#include <QStyleOptionViewItem>
#include <QVariant>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/binding/DoubleBinding.h"
#include "QtRocket/gui/widgets/UnitSpinBox.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "RecordingGuardHook.h"
#include "WidgetTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using DoubleCellDelegateTest = Test::GuiTest;
using Test::editorOf;
using Test::RecordingGuardHook;

/// A model of one row of two cells, "2.5" and "7", whose setData() takes any text.
class TwoCells
{
public:
    TwoCells() : m_model(1, 2)
    {
        m_model.setData(m_model.index(0, 0), QStringLiteral("2.5"));
        m_model.setData(m_model.index(0, 1), QStringLiteral("7"));
    }

    [[nodiscard]] QStandardItemModel& model() noexcept { return m_model; }
    [[nodiscard]] QModelIndex         cell(int column) const { return m_model.index(0, column); }

private:
    QStandardItemModel m_model;
};

/// The editors a delegate told of, with their columns.
struct OpenedEditors
{
    std::vector<QWidget*> editors;
    std::vector<int>      columns;

    [[nodiscard]] DoubleCellDelegate::Opened callback()
    {
        return [this](QWidget& editor, const QModelIndex& index) {
            editors.push_back(&editor);
            columns.push_back(index.column());
        };
    }
};

/// A delegate that edits the first column through @p binding and gives the second no binding.
[[nodiscard]] DoubleCellDelegate::BindingProvider firstColumn(
    const std::shared_ptr<DoubleBinding>& binding)
{
    return [binding](const QModelIndex& index) {
        return index.column() == 0 ? binding : std::shared_ptr<DoubleBinding>();
    };
}

TEST_F(DoubleCellDelegateTest, EditsACellInASpinBoxOverItsBinding)
{
    const TwoCells cells;
    OpenedEditors  opened;
    const auto     binding = std::make_shared<DoubleBinding>(0.025, unitGroup(UnitGroupId::LENGTH));
    const DoubleCellDelegate delegate(firstColumn(binding), opened.callback(),
                                      QStringLiteral("Test cells"), nullptr);
    QWidget                  parent;
    QWidget* const editor = delegate.createEditor(&parent, QStyleOptionViewItem(), cells.cell(0));
    auto* const    spin   = qobject_cast<UnitSpinBox*>(editor);
    ASSERT_NE(spin, nullptr);
    EXPECT_EQ(spin->parent(), &parent);
    EXPECT_EQ(spin->objectName(), QStringLiteral("cellEditor"));
    EXPECT_FALSE(spin->hasFrame());
    EXPECT_EQ(spin->binding(), binding);
    EXPECT_EQ(spin->text(), QStringLiteral("2.5"));  // the value in the binding's unit, cm
    EXPECT_EQ(opened.editors, std::vector<QWidget*>{editor});
    EXPECT_EQ(opened.columns, std::vector<int>{0});
}

TEST_F(DoubleCellDelegateTest, ACellWithoutABindingGetsNoEditor)
{
    const TwoCells cells;
    OpenedEditors  opened;
    const auto     binding = std::make_shared<DoubleBinding>(0.025, unitGroup(UnitGroupId::LENGTH));
    const DoubleCellDelegate delegate(firstColumn(binding), opened.callback(),
                                      QStringLiteral("Test cells"), nullptr);
    QWidget                  parent;
    EXPECT_EQ(delegate.createEditor(&parent, QStyleOptionViewItem(), cells.cell(1)), nullptr);
    EXPECT_TRUE(opened.editors.empty());
}

TEST_F(DoubleCellDelegateTest, TheCommitWritesTheBindingNotTheModel)
{
    TwoCells   cells;
    const auto binding = std::make_shared<DoubleBinding>(0.025, unitGroup(UnitGroupId::LENGTH));
    const DoubleCellDelegate delegate(firstColumn(binding), {}, QStringLiteral("Test cells"),
                                      nullptr);
    QWidget                  parent;
    auto* const              spin = qobject_cast<UnitSpinBox*>(
        delegate.createEditor(&parent, QStyleOptionViewItem(), cells.cell(0)));
    ASSERT_NE(spin, nullptr);
    QLineEdit* const edit = editorOf(*spin);
    ASSERT_NE(edit, nullptr);
    edit->setText(QStringLiteral("4"));
    edit->setModified(true);
    // The view's data set again (a dataChanged()) keeps the typed text.
    delegate.setEditorData(spin, cells.cell(0));
    EXPECT_EQ(edit->text(), QStringLiteral("4"));
    delegate.setModelData(spin, &cells.model(), cells.cell(0));
    EXPECT_EQ(binding->value(), 0.04);
    EXPECT_EQ(cells.cell(0).data().toString(), QStringLiteral("2.5"));
    EXPECT_EQ(spin->text(), QStringLiteral("4"));
}

TEST_F(DoubleCellDelegateTest, EscapeDropsTheEditAndClosesTheEditor)
{
    const TwoCells cells;
    const auto     binding = std::make_shared<DoubleBinding>(0.025, unitGroup(UnitGroupId::LENGTH));
    DoubleCellDelegate delegate(firstColumn(binding), {}, QStringLiteral("Test cells"), nullptr);
    QWidget            parent;
    auto* const        spin = qobject_cast<UnitSpinBox*>(
        delegate.createEditor(&parent, QStyleOptionViewItem(), cells.cell(0)));
    ASSERT_NE(spin, nullptr);
    QLineEdit* const edit = editorOf(*spin);
    ASSERT_NE(edit, nullptr);
    edit->setText(QStringLiteral("4"));
    edit->setModified(true);
    // The view installs its delegate as the editor's event filter.
    spin->installEventFilter(&delegate);
    const QSignalSpy closed(&delegate, &QAbstractItemDelegate::closeEditor);
    QKeyEvent        escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
    QCoreApplication::sendEvent(spin, &escape);
    ASSERT_EQ(closed.count(), 1);
    EXPECT_EQ(closed.at(0).at(1).value<QAbstractItemDelegate::EndEditHint>(),
              QAbstractItemDelegate::RevertModelCache);
    EXPECT_EQ(spin->text(), QStringLiteral("2.5"));
    EXPECT_FALSE(spin->commitEdit());
    EXPECT_EQ(binding->value(), 0.025);
}

TEST_F(DoubleCellDelegateTest, AProvidersFailureIsReportedAndOpensNoEditor)
{
    const TwoCells           cells;
    const RecordingGuardHook hook;
    OpenedEditors            opened;
    const DoubleCellDelegate delegate(
        [](const QModelIndex& /*index*/) -> std::shared_ptr<DoubleBinding> {
            bug("a provider's broken invariant");
        },
        opened.callback(), QStringLiteral("Test cells"), nullptr);
    QWidget parent;
    EXPECT_EQ(delegate.createEditor(&parent, QStyleOptionViewItem(), cells.cell(0)), nullptr);
    ASSERT_EQ(hook.failures().size(), 1U);
    EXPECT_EQ(hook.failures().front().context, QStringLiteral("Test cells"));
    EXPECT_TRUE(opened.editors.empty());
}

TEST_F(DoubleCellDelegateTest, WithoutAProviderEditsTheModelsText)
{
    // The fin points' table: Qt's line edit on the model's text, which setData() parses.
    TwoCells                 cells;
    const DoubleCellDelegate delegate(nullptr);
    QWidget                  parent;
    QWidget* const editor = delegate.createEditor(&parent, QStyleOptionViewItem(), cells.cell(1));
    auto* const    edit   = qobject_cast<QLineEdit*>(editor);
    ASSERT_NE(edit, nullptr);
    delegate.setEditorData(edit, cells.cell(1));
    EXPECT_EQ(edit->text(), QStringLiteral("7"));
    cells.model().setData(cells.cell(1), QStringLiteral("8"));
    delegate.setEditorData(edit, cells.cell(1));  // untouched: it follows the model
    EXPECT_EQ(edit->text(), QStringLiteral("8"));
    edit->setText(QStringLiteral("9.5"));
    edit->setModified(true);
    cells.model().setData(cells.cell(1), QStringLiteral("10"));
    delegate.setEditorData(edit, cells.cell(1));  // typed in: it keeps its text
    EXPECT_EQ(edit->text(), QStringLiteral("9.5"));
    delegate.setModelData(edit, &cells.model(), cells.cell(1));
    EXPECT_EQ(cells.cell(1).data().toString(), QStringLiteral("9.5"));
}

}  // namespace

}  // namespace QtRocket::Gui

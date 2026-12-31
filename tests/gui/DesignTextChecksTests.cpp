#include "DesignTextChecks.h"

#include <QLabel>
#include <QStandardItem>
#include <QStandardItemModel>
#include <QString>
#include <QTableView>
#include <QTextEdit>
#include <QVBoxLayout>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/QtStrings.h"

namespace QtRocket::Gui::Test
{

namespace
{

using DesignTextChecksTest = GuiTest;

TEST_F(DesignTextChecksTest, SeesWhatQtWouldLoadForALabel)
{
    const QString name = QtStrings::fromUtf8(pictureName());
    EXPECT_FALSE(showsPlainly(name, name));
    EXPECT_FALSE(showsPlainly(name, name, Qt::RichText));
    EXPECT_TRUE(showsPlainly(name, name, Qt::PlainText));
    EXPECT_TRUE(showsPlainly(QStringLiteral("<html>%1</html>").arg(name.toHtmlEscaped()), name));
    // An escaped text without a tag is no rich text for Qt, and shows its entities.
    EXPECT_FALSE(showsPlainly(QStringLiteral("A &amp; B"), QStringLiteral("A & B")));
    EXPECT_TRUE(showsPlainly(QStringLiteral("A & B"), QStringLiteral("A & B")));

    QLabel label(name);
    EXPECT_FALSE(showsPlainly(label, name));
    label.setTextFormat(Qt::PlainText);
    EXPECT_TRUE(showsPlainly(label, name));
}

TEST_F(DesignTextChecksTest, FindsTheTextsOfAWindowThatLoad)
{
    const QString name = QtStrings::fromUtf8(pictureName());
    QWidget       window;
    auto*         layout = makeChild<QVBoxLayout>(&window);
    auto*         label  = makeChild<QLabel>(&window, QStringLiteral("Nose cone"));
    layout->addWidget(label);
    auto* edit = makeChild<QTextEdit>(&window);
    edit->setPlainText(name);
    layout->addWidget(edit);
    QStandardItemModel model(2, 1);
    auto*              view = makeChild<QTableView>(&window);
    view->setModel(&model);
    layout->addWidget(view);
    model.setData(model.index(1, 0), name);
    EXPECT_EQ(textsThatLoad(window), QStringList());

    label->setObjectName(QStringLiteral("name"));
    label->setText(name);
    window.setToolTip(name);
    model.setData(model.index(1, 0), name, Qt::ToolTipRole);
    model.setHeaderData(0, Qt::Horizontal, name, Qt::ToolTipRole);
    const QStringList found = textsThatLoad(window);
    ASSERT_EQ(found.size(), 4);
    EXPECT_TRUE(found.at(0).startsWith(QStringLiteral("QWidget , tool tip: data:image/svg+xml")));
    EXPECT_TRUE(found.at(1).startsWith(QStringLiteral("QLabel name, text: data:image/svg+xml")));
    EXPECT_TRUE(found.at(2).startsWith(QStringLiteral("QTableView , header: ")));
    EXPECT_TRUE(found.at(3).startsWith(QStringLiteral("QTableView , item: ")));
}

}  // namespace

}  // namespace QtRocket::Gui::Test

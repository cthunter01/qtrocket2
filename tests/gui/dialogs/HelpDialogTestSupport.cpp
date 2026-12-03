#include "dialogs/HelpDialogTestSupport.h"

#include <QKeySequence>
#include <QPushButton>
#include <QString>
#include <QStringList>
#include <QTest>
#include <QTextBlock>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextFragment>
#include <QWidget>
#include <Qt>
#include <QtContainerFwd>

#include <gtest/gtest.h>

#include "QtRocket/gui/widgets/DescriptionArea.h"

namespace QtRocket::Gui::Test
{

QStringList documentLinkTargets(const QTextDocument& document)
{
    QStringList targets;
    for (QTextBlock block = document.begin(); block.isValid(); block = block.next())
    {
        for (QTextBlock::iterator fragment = block.begin(); !fragment.atEnd(); ++fragment)
        {
            const QTextCharFormat format = fragment.fragment().charFormat();
            if (format.isAnchor())
            {
                targets.append(format.anchorHref());
            }
        }
    }
    return targets;
}

bool keysSelectAllOf(DescriptionArea& area)
{
    QTest::keySequence(&area, QKeySequence::SelectAll);
    const QTextCursor cursor = area.textCursor();
    QTextCursor       whole(area.document());
    whole.select(QTextCursor::Document);
    return cursor.hasSelection() && cursor.selectionStart() == whole.selectionStart() &&
           cursor.selectionEnd() == whole.selectionEnd();
}

void closeHelpDialog(QWidget& dialog, HelpDialogClose how)
{
    switch (how)
    {
        case HelpDialogClose::CLOSE_BUTTON:
            if (auto* const close = dialog.findChild<QPushButton*>(QStringLiteral("close"));
                close != nullptr)
            {
                close->click();
            }
            break;
        case HelpDialogClose::ESCAPE:
            QTest::keyClick(&dialog, Qt::Key_Escape);
            break;
        case HelpDialogClose::RETURN:
            QTest::keyClick(&dialog, Qt::Key_Return);
            break;
        case HelpDialogClose::WINDOW_CLOSE_BUTTON:
            dialog.close();
            break;
    }
    if (dialog.isVisible())
    {
        ADD_FAILURE() << "the dialog stays open";
        dialog.close();
    }
}

}  // namespace QtRocket::Gui::Test

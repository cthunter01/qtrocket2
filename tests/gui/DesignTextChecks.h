#pragma once

#include <string>

#include <QString>
#include <Qt>
#include <QtContainerFwd>

#include <gtest/gtest.h>

class QLabel;
class QWidget;

namespace QtRocket::Gui::Test
{

/// A name as the design of a stranger may hold it: an <img> with a picture in a data: URL (which
/// Qt would load and draw), an '&' and a '<' that begins no tag.
[[nodiscard]] std::string pictureName();

/// Whether a text that Qt shows as @p format is, for the user, the plain text @p expected and Qt
/// loads nothing for it (a picture, a style sheet): what holds for a text of a design in a label
/// of that format, and in a tool tip (Qt::AutoText). The failure's message says what is shown or
/// loaded.
[[nodiscard]] ::testing::AssertionResult showsPlainly(const QString& text, const QString& expected,
                                                      Qt::TextFormat format = Qt::AutoText);

/// showsPlainly() of the text of @p label in its format.
[[nodiscard]] ::testing::AssertionResult showsPlainly(const QLabel& label, const QString& expected);

/// Every text of @p root and of the widgets in it for which Qt would load something, each once, as
/// "<class> <object name>, <where>: <what it loads>": the labels and the rich text areas, the
/// tool tips, status tips and "What's This" texts, the tabs' tool tips, the tool tips of the
/// menus that show them, and the item views' tool tips of every item and header.
[[nodiscard]] QStringList textsThatLoad(const QWidget& root);

}  // namespace QtRocket::Gui::Test

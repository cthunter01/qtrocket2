#include "DesignTextChecks.h"

#include <format>
#include <string>
#include <string_view>

#include <QAbstractItemModel>
#include <QAbstractItemView>
#include <QAction>
#include <QLabel>
#include <QLatin1String>
#include <QList>
#include <QMenu>
#include <QModelIndex>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTabBar>
#include <QTextDocument>
#include <QTextEdit>
#include <QUrl>
#include <QVariant>
#include <QWidget>
#include <Qt>
#include <QtContainerFwd>

#include <gtest/gtest.h>

#include "QtRocket/gui/util/QtStrings.h"

namespace QtRocket::Gui::Test
{

namespace
{

/// A document that notes what it is asked to load, and loads nothing.
class NotingDocument final : public QTextDocument
{
public:
    [[nodiscard]] const QStringList& loads() const noexcept { return m_loads; }

protected:
    QVariant loadResource(int /*type*/, const QUrl& name) override
    {
        m_loads.append(name.toString());
        // Not null: Qt then looks for nothing else.
        return QString();
    }

private:
    QStringList m_loads;
};

/// What Qt shows of a text, and what it loads for it.
struct Shown
{
    QString     text;
    QStringList loads;
};

/// @p text shown as @p format, by QLabel's and QToolTip's rule.
[[nodiscard]] Shown shownAs(const QString& text, Qt::TextFormat format)
{
    if (format == Qt::PlainText || (format == Qt::AutoText && !Qt::mightBeRichText(text)))
    {
        return {.text = text, .loads = {}};
    }
    NotingDocument document;
    document.setHtml(text);
    static_cast<void>(document.size());  // lays it out, which asks for the pictures
    QStringList loads = document.loads();
    loads.removeDuplicates();
    return {.text = document.toPlainText(), .loads = loads};
}

/// Collects textsThatLoad().
class Collector
{
public:
    [[nodiscard]] const QStringList& found() const noexcept { return m_found; }

    void readWidget(const QWidget& widget)
    {
        read(widget, QStringLiteral("tool tip"), widget.toolTip());
        read(widget, QStringLiteral("status tip"), widget.statusTip());
        read(widget, QStringLiteral("What's This"), widget.whatsThis());
        if (const auto* const label = qobject_cast<const QLabel*>(&widget); label != nullptr)
        {
            read(widget, QStringLiteral("text"), label->text(), label->textFormat());
        }
        if (const auto* const edit = qobject_cast<const QTextEdit*>(&widget); edit != nullptr)
        {
            read(widget, QStringLiteral("text"), edit->toHtml(), Qt::RichText);
        }
        if (const auto* const tabs = qobject_cast<const QTabBar*>(&widget); tabs != nullptr)
        {
            for (int tab = 0; tab < tabs->count(); ++tab)
            {
                read(widget, QStringLiteral("tab"), tabs->tabToolTip(tab));
            }
        }
        if (const auto* const menu = qobject_cast<const QMenu*>(&widget);
            menu != nullptr && menu->toolTipsVisible())
        {
            for (const QAction* const action : menu->actions())
            {
                read(widget, QStringLiteral("action"), action->toolTip());
            }
        }
        // A table's headers are views of its model too.
        if (const auto* const view = qobject_cast<const QAbstractItemView*>(&widget);
            view != nullptr && view->model() != nullptr && !widget.inherits("QHeaderView"))
        {
            readHeaders(*view, *view->model());
            readItems(*view, *view->model(), {});
        }
    }

private:
    void read(const QWidget& widget, const QString& where, const QString& text,
              Qt::TextFormat format = Qt::AutoText)
    {
        const Shown shown = shownAs(text, format);
        if (shown.loads.isEmpty())
        {
            return;
        }
        const QString line =
            QStringLiteral("%1 %2, %3: %4")
                .arg(QLatin1String(widget.metaObject()->className()), widget.objectName(), where,
                     shown.loads.join(QStringLiteral(" ")));
        if (!m_found.contains(line))
        {
            m_found.append(line);
        }
    }

    void readHeaders(const QAbstractItemView& view, const QAbstractItemModel& model)
    {
        for (int column = 0; column < model.columnCount(); ++column)
        {
            read(view, QStringLiteral("header"),
                 model.headerData(column, Qt::Horizontal, Qt::ToolTipRole).toString());
        }
    }

    void readItems(const QAbstractItemView& view, const QAbstractItemModel& model,
                   const QModelIndex& root)
    {
        QList<QModelIndex> parents{root};
        while (!parents.isEmpty())
        {
            const QModelIndex parent = parents.takeLast();
            for (int row = 0; row < model.rowCount(parent); ++row)
            {
                for (int column = 0; column < model.columnCount(parent); ++column)
                {
                    const QModelIndex index = model.index(row, column, parent);
                    read(view, QStringLiteral("item"), index.data(Qt::ToolTipRole).toString());
                }
                parents.append(model.index(row, 0, parent));
            }
        }
    }

    QStringList m_found;
};

}  // namespace

std::string pictureName()
{
    // <svg xmlns="http://www.w3.org/2000/svg"/>
    static constexpr std::string_view kSvg =
        "PHN2ZyB4bWxucz0iaHR0cDovL3d3dy53My5vcmcvMjAwMC9zdmciLz4=";
    return std::format("<img src=\"data:image/svg+xml;base64,{}\"> A & B < C", kSvg);
}

::testing::AssertionResult showsPlainly(const QString& text, const QString& expected,
                                        Qt::TextFormat format)
{
    const Shown shown = shownAs(text, format);
    if (!shown.loads.isEmpty())
    {
        return ::testing::AssertionFailure()
               << "Qt loads " << QtStrings::toUtf8(shown.loads.join(QStringLiteral(" "))) << " for "
               << QtStrings::toUtf8(text);
    }
    if (shown.text != expected)
    {
        return ::testing::AssertionFailure() << "shown is " << QtStrings::toUtf8(shown.text)
                                             << "\nexpected " << QtStrings::toUtf8(expected);
    }
    return ::testing::AssertionSuccess();
}

::testing::AssertionResult showsPlainly(const QLabel& label, const QString& expected)
{
    return showsPlainly(label.text(), expected, label.textFormat());
}

QStringList textsThatLoad(const QWidget& root)
{
    Collector collector;
    collector.readWidget(root);
    for (const QWidget* const widget : root.findChildren<QWidget*>())
    {
        collector.readWidget(*widget);
    }
    return collector.found();
}

}  // namespace QtRocket::Gui::Test

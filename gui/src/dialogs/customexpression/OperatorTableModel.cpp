#include "QtRocket/gui/dialogs/customexpression/OperatorTableModel.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

#include <QAbstractTableModel>
#include <QChar>
#include <QModelIndex>
#include <QObject>
#include <QString>
#include <QVariant>
#include <Qt>
#include <QtTypes>

#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/simulation/customexpression/CustomExpressionFunctions.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

namespace
{

/// The number of operators (Functions.AVAILABLE_OPERATORS.size()).
constexpr std::size_t kOperatorCount = std::tuple_size_v<
    std::remove_cvref_t<decltype(CustomExpressionFunctions::availableOperators())>>;

/// The descriptions of the operators by their keys.
using DescriptionTable = std::array<std::pair<std::string_view, QString>, kOperatorCount>;

/// Whether @p c is one of the chars Java's String.trim() removes (every char up to U+0020).
[[nodiscard]] bool isJavaTrimmed(QChar c) noexcept
{
    return c.unicode() <= u' ';
}

/// @p text as Java's String.trim() makes it.
[[nodiscard]] QString javaTrim(const QString& text)
{
    qsizetype begin = 0;
    qsizetype end   = text.size();
    while (begin < end && isJavaTrimmed(text.at(begin)))
    {
        ++begin;
    }
    while (end > begin && isJavaTrimmed(text.at(end - 1)))
    {
        --end;
    }
    return text.sliced(begin, end - begin);
}

/// Java's text.lastIndexOf(@p c, @p from): the last index at or before @p from (clamped to the
/// text) of @p c, -1 when there is none.
[[nodiscard]] qsizetype javaLastIndexOf(const QString& text, QChar c, qsizetype from)
{
    for (qsizetype index = std::min(from, text.size() - 1); index >= 0; --index)
    {
        if (text.at(index) == c)
        {
            return index;
        }
    }
    return -1;
}

/// The descriptions of the 37 operators by their keys (messages.properties:1333-1369), in the
/// order of availableOperators(), through tr().
[[nodiscard]] DescriptionTable descriptionTable()
{
    return {{
        //: Operator.mod
        {"Operator.mod", OperatorTableModel::tr("Modulo")},
        //: Operator.star
        {"Operator.star", OperatorTableModel::tr("Multiplication")},
        //: Operator.plus
        {"Operator.plus", OperatorTableModel::tr("Addition")},
        //: Operator.minus
        {"Operator.minus", OperatorTableModel::tr("Subtraction")},
        //: Operator.div
        {"Operator.div", OperatorTableModel::tr("Division")},
        //: Operator.pow
        {"Operator.pow", OperatorTableModel::tr("Exponentiation")},
        //: Operator.abs
        {"Operator.abs", OperatorTableModel::tr("Absolute value")},
        //: Operator.acos
        {"Operator.acos", OperatorTableModel::tr("Arc cosine")},
        //: Operator.asin
        {"Operator.asin", OperatorTableModel::tr("Arc sine")},
        //: Operator.atan
        {"Operator.atan", OperatorTableModel::tr("Arc tangent")},
        //: Operator.binf
        {"Operator.binf", OperatorTableModel::tr("Gives the fraction of values in a given range "
                                                 "(1st parameter) inside a bin with given lower "
                                                 "(2nd parameter) and upper (3rd parameter) "
                                                 "bounds")},
        //: Operator.cbrt
        {"Operator.cbrt", OperatorTableModel::tr("Cubic root")},
        //: Operator.ceil
        {"Operator.ceil", OperatorTableModel::tr("Ceiling (next integer value)")},
        //: Operator.cos
        {"Operator.cos", OperatorTableModel::tr("Cosine")},
        //: Operator.hcos
        {"Operator.hcos", OperatorTableModel::tr("Hyperbolic cosine")},
        //: Operator.exp
        {"Operator.exp", OperatorTableModel::tr("Euler's number raised to the value (e^x)")},
        //: Operator.expm1
        {"Operator.expm1",
         OperatorTableModel::tr("The same as exp(x)-1, but more accurate for small x")},
        //: Operator.floor
        {"Operator.floor", OperatorTableModel::tr("Floor (previous integer value)")},
        //: Operator.lclip
        {"Operator.lclip", OperatorTableModel::tr("Clips a value (1st parameter) to be no less "
                                                  "than a given value (2nd parameter)")},
        //: Operator.ln
        {"Operator.ln", OperatorTableModel::tr("Natural logarithm")},
        //: Operator.log10
        {"Operator.log10", OperatorTableModel::tr("Base 10 logarithm")},
        //: Operator.max
        {"Operator.max", OperatorTableModel::tr("The maximum value in a given range")},
        //: Operator.mean
        {"Operator.mean", OperatorTableModel::tr("The arithmetic mean of a given range")},
        //: Operator.min
        {"Operator.min", OperatorTableModel::tr("The minimum value in a given range")},
        //: Operator.random
        {"Operator.random", OperatorTableModel::tr("Random number between zero and given value")},
        //: Operator.rms
        {"Operator.rms", OperatorTableModel::tr("The root-mean-squared value of a given range")},
        //: Operator.round
        {"Operator.round", OperatorTableModel::tr("Round to nearest integer value")},
        //: Operator.sin
        {"Operator.sin", OperatorTableModel::tr("Sine")},
        //: Operator.hsin
        {"Operator.hsin", OperatorTableModel::tr("Hyperbolic sine")},
        //: Operator.sqrt
        {"Operator.sqrt", OperatorTableModel::tr("Square root")},
        //: Operator.stdev
        {"Operator.stdev", OperatorTableModel::tr("The standard deviation of a given range")},
        //: Operator.tan
        {"Operator.tan", OperatorTableModel::tr("Tangent")},
        //: Operator.htan
        {"Operator.htan", OperatorTableModel::tr("Hyperbolic tangent")},
        //: Operator.tnear
        {"Operator.tnear",
         OperatorTableModel::tr("Find the time corresponding to the point in a range (1st "
                                "parameter) nearest to a given value (2nd parameter)")},
        //: Operator.trapz
        {"Operator.trapz",
         OperatorTableModel::tr("Integrates the given range using trapezoidal integration")},
        //: Operator.uclip
        {"Operator.uclip", OperatorTableModel::tr("Clips a value (1st parameter) to be no greater "
                                                  "than a given value (2nd parameter)")},
        //: Operator.var
        {"Operator.var", OperatorTableModel::tr("The variance of a given range")},
    }};
}

/// The description of the key @p key in @p table.
/// @throws BugError for a key that is none of the table's
[[nodiscard]] QString describe(const DescriptionTable& table, std::string_view key)
{
    for (const auto& [entryKey, text] : table)
    {
        if (entryKey == key)
        {
            return text;
        }
    }
    bug("OperatorTableModel: no operator has the description key " + std::string(key));
}

}  // namespace

OperatorTableModel::OperatorTableModel(QObject* parent) : QAbstractTableModel(parent)
{
    const DescriptionTable table = descriptionTable();
    m_descriptions.reserve(kOperatorCount);
    for (const CustomExpressionFunctions::Operator& entry :
         CustomExpressionFunctions::availableOperators())
    {
        m_descriptions.push_back(describe(table, entry.descriptionKey));
    }
}

OperatorTableModel::~OperatorTableModel() = default;

int OperatorTableModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(kOperatorCount);
}

int OperatorTableModel::columnCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : kColumnCount;
}

QVariant OperatorTableModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.parent().isValid() || index.row() < 0 ||
        index.row() >= rowCount() || index.column() < 0 || index.column() >= kColumnCount)
    {
        return {};
    }
    if (role == Qt::DisplayRole)
    {
        return index.column() == kOperatorColumn ? getOperatorAt(index.row())
                                                 : getDescriptionAt(index.row());
    }
    if (role == Qt::ToolTipRole && index.column() == kDescriptionColumn)
    {
        return wrapDescription(getDescriptionAt(index.row()));
    }
    return {};
}

QVariant OperatorTableModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole || section < 0 ||
        section >= kColumnCount)
    {
        return {};
    }
    return columnName(section);
}

Qt::ItemFlags OperatorTableModel::flags(const QModelIndex& index) const
{
    if (!index.isValid())
    {
        return Qt::NoItemFlags;
    }
    return Qt::ItemIsEnabled | Qt::ItemIsSelectable;
}

QString OperatorTableModel::columnName(int column)
{
    switch (column)
    {
        case kOperatorColumn:
            //: customExpression.Operator
            return tr("Operator");
        case kDescriptionColumn:
            //: customExpression.Description
            return tr("Description");
        default:
            bug("OperatorTableModel: the column " + std::to_string(column) +
                " is not one of the table's");
    }
}

QString OperatorTableModel::getOperatorAt(int row) const
{
    checkRow(row);
    return QtStrings::fromUtf8(
        CustomExpressionFunctions::availableOperators().at(static_cast<std::size_t>(row)).text);
}

QString OperatorTableModel::getDescriptionAt(int row) const
{
    checkRow(row);
    return m_descriptions.at(static_cast<std::size_t>(row));
}

QString OperatorTableModel::description(std::string_view key)
{
    return describe(descriptionTable(), key);
}

QString OperatorTableModel::wrapDescription(const QString& text, int width)
{
    // Java's recursion, as a loop: each turn adds one line of the text left.
    QString   wrapped;
    QString   rest  = javaTrim(text);
    const int limit = std::max(width, 1);
    while (rest.size() >= limit)
    {
        // A line end among the first chars: the first line, a blank line and the rest.
        if (const qsizetype lineEnd = rest.indexOf(u'\n');
            lineEnd >= 0 && lineEnd < static_cast<qsizetype>(limit))
        {
            wrapped += javaTrim(rest.first(lineEnd)) + QStringLiteral("\n\n");
            rest = javaTrim(rest.sliced(lineEnd + 1));
            continue;
        }
        qsizetype place =
            std::max({javaLastIndexOf(rest, u' ', limit), javaLastIndexOf(rest, u'\t', limit),
                      javaLastIndexOf(rest, u'-', limit)});
        if (place < 1)
        {
            // No break (Java: StringIndexOutOfBoundsException) or only the first char (Java:
            // a recursion without end): the first chars make a line of their own.
            place = limit;
        }
        wrapped += javaTrim(rest.first(place)) + QChar(u'\n');
        rest = javaTrim(rest.sliced(place));
    }
    return wrapped + rest;
}

void OperatorTableModel::checkRow(int row) const
{
    if (row < 0 || row >= rowCount())
    {
        bug("OperatorTableModel: the row " + std::to_string(row) + " is not one of the table's");
    }
}

}  // namespace QtRocket::Gui

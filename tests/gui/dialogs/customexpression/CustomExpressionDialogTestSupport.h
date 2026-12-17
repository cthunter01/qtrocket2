#pragma once

// What the tests of the custom expressions' dialogs share (dialogs/customexpression/): the design
// of the probe expression-builder (tools/openrocket-probes), whose two custom expressions the
// Variable Selector's rows end with, and a table's column read back in its rows' order.

#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

class QAbstractItemModel;
class QString;

namespace QtRocket
{
class OpenRocketDocument;
}  // namespace QtRocket

namespace QtRocket::Gui
{
class ExpressionSelectorDialog;
}  // namespace QtRocket::Gui

namespace QtRocket::Gui::Test
{

/// The design of the probe expression-builder: a new rocket (OpenRocketDocumentFactory::
/// createNewRocket()) with two custom expressions, as a design file brings them
/// (addCustomExpression()): "Builder probe energy" (symbol qtrProbeEk, unit J, ".5*m*Vt^2") and
/// "Builder probe odd" (qtrProbeOdd, "furlongs", "h"). Their symbols are the probe's own, so that
/// the types they register (OpenRocketDocument::getFlightDataTypes()) meet no other test's.
[[nodiscard]] std::unique_ptr<OpenRocketDocument> builderProbeDocument();

/// The display texts of @p model's column @p column, row by row, as UTF-8.
[[nodiscard]] std::vector<std::string> selectorColumnTexts(const QAbstractItemModel& model,
                                                           int                       column);

/// @p texts as strings, to compare with selectorColumnTexts() (an EXPECT_EQ of string_views
/// trips GCC's -Wnull-dereference).
[[nodiscard]] std::vector<std::string> selectorTexts(std::span<const std::string_view> texts);

/// Selects the row of @p selector's table whose text in the inserted column is @p text (as a
/// click on it does): whether there is one.
bool selectSelectorRow(const ExpressionSelectorDialog& selector, const QString& text);

}  // namespace QtRocket::Gui::Test

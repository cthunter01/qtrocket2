#include "QtRocket/gui/dialogs/extension/RollControlConfigurator.h"

#include <algorithm>
#include <array>
#include <functional>
#include <memory>
#include <string>

#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QString>
#include <QWidget>
#include <Qt>

#include "QtRocket/gui/binding/BindingContext.h"
#include "QtRocket/gui/binding/DoubleBinding.h"
#include "QtRocket/gui/binding/ObjectSelection.h"
#include "QtRocket/gui/binding/PropertySource.h"
#include "QtRocket/gui/binding/SliderMapping.h"
#include "QtRocket/gui/binding/StringBinding.h"
#include "QtRocket/gui/dialogs/extension/SimulationExtensionConfiguratorDialog.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/widgets/BindingScope.h"
#include "QtRocket/gui/widgets/TextCommitter.h"
#include "QtRocket/rocket/FinSet.h"
#include "QtRocket/simulation/extension/SimulationExtension.h"
#include "QtRocket/simulation/extension/example/RollControl.h"
#include "QtRocket/unit/UnitGroup.h"

namespace QtRocket::Gui
{

namespace
{

/// The rows of the grid.
constexpr int kNameRow        = 0;
constexpr int kStartTimeRow   = 1;
constexpr int kSetPointRow    = 2;
constexpr int kFinRateRow     = 3;
constexpr int kMaxFinAngleRow = 4;
constexpr int kPidRow         = 5;
constexpr int kFirstHintRow   = 6;
constexpr int kKpRow          = 9;
constexpr int kKiRow          = 10;
/// The columns a full-width line spans (Java: "span4"), and those the fin set name's field spans
/// after its label (Java: "growx, span3").
constexpr int kColumns     = 4;
constexpr int kNameColumns = 3;

/// A source of the number property of @p get and @p set (Java: DoubleModel(extension, "<Name>",
/// ...), its reflection's get<Name>() and set<Name>()).
[[nodiscard]] DoubleSource rollControlSource(double (RollControl::*get)() const,
                                             void (RollControl::*set)(double))
{
    return DoubleSource::ofObject<RollControl>({
        .get = [get](const RollControl& roll) { return std::invoke(get, roll); },
        .set = [set](RollControl& roll, const double& value) { std::invoke(set, roll, value); },
    });
}

/// What a number row edits (Java: addRow(prompt, fieldName, units, min, max)).
struct NumberRow
{
    int          row;
    QString      label;
    QString      property;
    DoubleSource source;
    UnitGroupId  units;
    double       min;
    double       max;
};

/// Adds @p number to @p dialog over @p selection: its binding bounded by the row's range and its
/// slider linear over the same range (OpenRocket bug 139: Java's getSliderModel(0, 1000)).
void addNumberRow(SimulationExtensionConfiguratorDialog& dialog,
                  const std::shared_ptr<BindingContext>& selection, const NumberRow& number)
{
    const auto binding = dialog.bindings().make<DoubleBinding>(
        selection, number.source, unitGroup(number.units),
        DoubleBinding::Options{.min = number.min, .max = number.max});
    dialog.addNumberRow(number.row, number.label, binding, number.property,
                        SliderMapping::linear(number.min, number.max));
}

/// A line over the four columns (Java: "span4, wrap").
QLabel& addLine(const SimulationExtensionConfiguratorDialog& dialog, int row, const QString& text)
{
    auto* const label = makeChild<QLabel>(&dialog.configurationPanel(), text);
    // The hints line their numbers up with spaces, which plain text keeps.
    label->setTextFormat(Qt::PlainText);
    dialog.configurationGrid().addWidget(label, row, 0, 1, kColumns);
    return *label;
}

}  // namespace

bool RollControlConfigurator::supports(const SimulationExtension& extension) const
{
    return dynamic_cast<const RollControl*>(&extension) != nullptr;
}

void RollControlConfigurator::buildConfigurationComponent(
    SimulationExtension&                   extension, const Simulation& /*simulation*/,
    SimulationExtensionConfiguratorDialog& dialog) const
{
    auto&         roll      = extensionAs<RollControl>(extension);
    BindingScope& bindings  = dialog.bindings();
    const auto    selection = bindings.keepContext(ObjectSelection::make<RollControl>(roll));
    QWidget&      panel     = dialog.configurationPanel();
    QGridLayout&  grid      = dialog.configurationGrid();

    // Java: "Control FinSet Name:", then a JTextField ("growx, span3, wrap") whose focus loss sets
    // the name.
    grid.addWidget(makeChild<QLabel>(&panel,
                                     //: Hard-coded English in OpenRocket (RollControlConfigurator)
                                     tr("Control FinSet Name:")),
                   kNameRow, 0);
    auto* const name = makeChild<QLineEdit>(&panel);
    name->setObjectName(QStringLiteral("finSetName"));
    grid.addWidget(name, kNameRow, 1, 1, kNameColumns);
    dialog.textCommitter().addField(
        *name,
        bindings.make<StringBinding>(
            selection,
            StringSource::ofObject<RollControl>({
                .get = [](const RollControl& control) { return control.getControlFinName(); },
                .set = [](RollControl&       control,
                          const std::string& text) { control.setControlFinName(text); },
            })));

    // Java: addRow("Start Time", "StartTime", UnitGroup.UNITS_SHORT_TIME, 0.0, 1200.0).
    addNumberRow(
        dialog, selection,
        {.row = kStartTimeRow,
         //: Hard-coded English in OpenRocket (RollControlConfigurator): "Start Time" + ":"
         .label    = tr("Start Time:"),
         .property = QStringLiteral("StartTime"),
         .source   = rollControlSource(&RollControl::getStartTime, &RollControl::setStartTime),
         .units    = UnitGroupId::SHORT_TIME,
         .min      = 0,
         .max      = kStartTimeMax});
    // Java: addRow("Desired Roll Rate", "SetPoint", UnitGroup.UNITS_ROLL, -10.0, 10.0).
    addNumberRow(dialog, selection,
                 {.row = kSetPointRow,
                  //: Hard-coded English in OpenRocket (RollControlConfigurator)
                  .label    = tr("Desired Roll Rate:"),
                  .property = QStringLiteral("SetPoint"),
                  .source = rollControlSource(&RollControl::getSetPoint, &RollControl::setSetPoint),
                  .units  = UnitGroupId::ROLL,
                  .min    = kSetPointMin,
                  .max    = kSetPointMax});
    // Java: addRow("Max Fin Turn Rate", "FinRate", UnitGroup.UNITS_ROLL, 0, 10).
    addNumberRow(dialog, selection,
                 {.row = kFinRateRow,
                  //: Hard-coded English in OpenRocket (RollControlConfigurator)
                  .label    = tr("Max Fin Turn Rate:"),
                  .property = QStringLiteral("FinRate"),
                  .source   = rollControlSource(&RollControl::getFinRate, &RollControl::setFinRate),
                  .units    = UnitGroupId::ROLL,
                  .min      = 0,
                  .max      = kFinRateMax});
    // Java: addRow("Max Fin Angle", "MaxFinAngle", UnitGroup.UNITS_ANGLE, 0, 0.25). OpenRocket bug
    // 140: the extension's default, 15 degrees, lies above 0.25 rad; the row ends at the largest
    // cant of a fin set, which is that default.
    addNumberRow(
        dialog, selection,
        {.row = kMaxFinAngleRow,
         //: Hard-coded English in OpenRocket (RollControlConfigurator)
         .label    = tr("Max Fin Angle:"),
         .property = QStringLiteral("MaxFinAngle"),
         .source   = rollControlSource(&RollControl::getMaxFinAngle, &RollControl::setMaxFinAngle),
         .units    = UnitGroupId::ANGLE,
         .min      = 0,
         .max      = FinSet::kMaxCantRadians});

    // Java: "PID parameters:" ("newline 0.25in, span4, wrap"), then the three hints ("gapbefore
    // indent, span4, wrap").
    QLabel& pid = addLine(dialog, kPidRow,
                          //: Hard-coded English in OpenRocket (RollControlConfigurator)
                          tr("PID parameters:"));
    pid.setContentsMargins(0, std::max(0, kPidGap - std::max(0, grid.verticalSpacing())), 0, 0);
    const std::array<QString, 3> hints{
        //: Hard-coded English in OpenRocket (RollControlConfigurator)
        tr("At M=0.3 KP oscillation threshold between 0.35 and 0.4.    Good KI=3"),
        //: Hard-coded English in OpenRocket (RollControlConfigurator)
        tr("At M=0.6 KP oscillation threshold between 0.07 and 0.08    Good KI=2"),
        //: Hard-coded English in OpenRocket (RollControlConfigurator)
        tr("At M=0.9 KP oscillation threshold between 0.013 and 0.014  Good KI=0.5"),
    };
    int row = kFirstHintRow;
    for (const QString& hint : hints)
    {
        addLine(dialog, row++, hint).setContentsMargins(kIndentGap, 0, 0, 0);
    }

    // Java: addRow("KP (Proportional)", "KP", UnitGroup.UNITS_COEFFICIENT, 0.0, 0.02).
    addNumberRow(dialog, selection,
                 {.row = kKpRow,
                  //: Hard-coded English in OpenRocket (RollControlConfigurator)
                  .label    = tr("KP (Proportional):"),
                  .property = QStringLiteral("KP"),
                  .source   = rollControlSource(&RollControl::getKP, &RollControl::setKP),
                  .units    = UnitGroupId::COEFFICIENT,
                  .min      = 0,
                  .max      = kKpMax});
    // Java: addRow("KI (Integrated)", "KI", UnitGroup.UNITS_COEFFICIENT, 0.0, 1.0).
    addNumberRow(dialog, selection,
                 {.row = kKiRow,
                  //: Hard-coded English in OpenRocket (RollControlConfigurator)
                  .label    = tr("KI (Integrated):"),
                  .property = QStringLiteral("KI"),
                  .source   = rollControlSource(&RollControl::getKI, &RollControl::setKI),
                  .units    = UnitGroupId::COEFFICIENT,
                  .min      = 0,
                  .max      = kKiMax});
}

}  // namespace QtRocket::Gui

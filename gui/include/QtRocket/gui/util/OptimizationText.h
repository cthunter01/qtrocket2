#pragma once

#include <string_view>
#include <vector>

#include <QCoreApplication>
#include <QString>

namespace QtRocket
{
class OptimizableParameter;
class SimulationModifier;
}  // namespace QtRocket

namespace QtRocket::Gui
{

/// The texts of the rocket optimizer that the core keeps in English with their keys of OpenRocket's
/// messages.properties (Milestone 7): every simulation modifier's name and description
/// (optimization.modifier.*, the "! Modifiers" block; SimulationModifier::getNameKey() and
/// getDescriptionKey(), the name key followed by ".desc") and the optimizable parameters' names
/// (<Java class>.name, the "! Optimization parameters" block; OptimizableParameter::getNameKey()),
/// each a tr() of the English text with its key as the translator comment. What OpenRocket shows
/// through trans.get() (SimulationModifier.getName() and getDescription() of
/// AbstractSimulationModifier, OptimizableParameter.getName()), the GUI shows through these: the
/// Rocket optimization dialog's modifier tree (SimulationModifierTreeModel), its table of the
/// chosen modifiers (ParameterSelectionTableModel), its parameter combo box and the optimization
/// plot's labels (run 3's OptimizationPlot passes text() as its model's translator).
///
/// A key the table does not hold gives the English text it was asked with, as it is.
class OptimizationText final
{
    Q_DECLARE_TR_FUNCTIONS(OptimizationText)

public:
    /// A text of the table: its key of messages.properties and its translated text.
    struct Entry
    {
        std::string_view key;
        QString          text;
    };

    OptimizationText() = delete;

    /// The text of @p key, whose English text is @p englishText: the table's translation of the
    /// key, or @p englishText as it is when the table does not hold the key.
    [[nodiscard]] static QString text(std::string_view key, std::string_view englishText);

    /// Whether the table holds @p key.
    [[nodiscard]] static bool hasText(std::string_view key);

    /// The name @p modifier shows ("Length": the text of its getNameKey(); Java's getName()).
    [[nodiscard]] static QString modifierName(const SimulationModifier& modifier);

    /// The description @p modifier shows ("Optimize the nose cone length.": the text of its
    /// getDescriptionKey(); Java's getDescription()).
    [[nodiscard]] static QString modifierDescription(const SimulationModifier& modifier);

    /// The name @p parameter shows: the text of its getNameKey() followed by its getNameSuffix()
    /// ("Apogee altitude", "Stability (cal)"; Java's getName(), StabilityParameter's with the
    /// default unit at the time of the call).
    [[nodiscard]] static QString parameterName(const OptimizableParameter& parameter);

    /// The whole table, in messages.properties' order: 38 modifier names, each followed by its
    /// description, then the 8 parameter names (the two stability parameters share theirs).
    [[nodiscard]] static std::vector<Entry> entries();
};

}  // namespace QtRocket::Gui

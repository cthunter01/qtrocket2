#pragma once

#include <functional>
#include <string>

#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/TransitionShape.h"

namespace QtRocket
{

/// The texts of the parts detail (PartsDetail), each with OpenRocket's English text as its
/// default (PartsDetailVisitorStrategy.java:96-108).
///
/// OpenRocket bug (to be numbered): The reports' labels are English constants without message keys
/// OpenRocket prints these labels in English whatever the language of its window: they are Java
/// constants, not messages. QtRocket's report takes them from its caller, so that the GUI gives
/// the tr() of each (the core is Qt-free and translates nothing). A label keeps the blanks
/// OpenRocket's has, as the one that separates it from its value.
///
/// Two texts OpenRocket does translate, a component's type name and a nose cone's shape name,
/// are functions here, as the core knows the English names alone.
struct PartsDetailTexts
{
    /// The label of a parachute's line count (LINES).
    std::string lines{"Lines: "};
    /// The labels of a part's mass and length and of a fin set's thickness (MASS, LEN, THICK).
    std::string mass{"Mass: "};
    std::string len{"Len: "};
    std::string thick{"Thick: "};
    /// A diameter's label (DIAMETER), "Dia", and what follows it in the small style for the
    /// inner and the outer one (INNER, OUTER).
    std::string inner{"in "};
    std::string diameter{"Dia"};
    std::string outer{"out"};
    /// The labels of a streamer's strip (WIDTH, LENGTH).
    std::string width{"Width"};
    std::string length{"Length"};
    /// The name of a parachute's second row (SHROUD_LINES).
    std::string shroudLines{"Shroud Lines"};
    /// The labels of a transition's diameters (AFT_DIAMETER, FORE_DIAMETER).
    std::string aftDiameter{"Aft Dia: "};
    std::string foreDiameter{"Fore Dia: "};
    /// The title (PARTS_DETAIL).
    std::string partsDetail{"Parts Detail"};

    /// The type name of a stage, a pod set or a booster set before its name
    /// (RocketComponent.getComponentName(), a translated text in OpenRocket): the component's
    /// own, English one by default.
    std::function<std::string(const RocketComponent&)> componentTypeName{
        [](const RocketComponent& component) { return component.getComponentName(); }};

    /// A nose cone's shape name (Transition.Shape.getName(), a translated text in OpenRocket):
    /// the core's English one by default.
    std::function<std::string(TransitionShape)> shapeName{
        [](TransitionShape shape) { return std::string(displayName(shape)); }};
};

}  // namespace QtRocket

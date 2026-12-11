#include "QtRocket/componentanalysis/CADataType.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/componentanalysis/CADataBranch.h"
#include "QtRocket/componentanalysis/CADataTypeGroup.h"
#include "QtRocket/componentanalysis/CADomainDataType.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/Bulkhead.h"
#include "QtRocket/rocket/CenteringRing.h"
#include "QtRocket/rocket/EllipticalFinSet.h"
#include "QtRocket/rocket/EngineBlock.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/FreeformFinSet.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/rocket/LaunchLug.h"
#include "QtRocket/rocket/MassComponent.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/Parachute.h"
#include "QtRocket/rocket/ParallelStage.h"
#include "QtRocket/rocket/PodSet.h"
#include "QtRocket/rocket/RailButton.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/ShockCord.h"
#include "QtRocket/rocket/Streamer.h"
#include "QtRocket/rocket/Transition.h"
#include "QtRocket/rocket/TrapezoidFinSet.h"
#include "QtRocket/rocket/TubeCoupler.h"
#include "QtRocket/rocket/TubeFinSet.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Strings.h"
#include "rocket/TestRockets.h"

namespace
{

using QtRocket::CADataType;
using QtRocket::CADataTypeGroup;
using QtRocket::CADataTypeId;
using QtRocket::RocketComponent;
using QtRocket::UnitGroupId;

[[nodiscard]] const CADataType& type(CADataTypeId id)
{
    return CADataType::get(id);
}

/// The rocket of CADataTypeTest's mocked configuration, built for real: a stage, a body tube (an
/// aerodynamic component) holding a trapezoidal fin set and a mass component (which is not
/// aerodynamic). getAllActiveComponents() lists them in that order, after the rocket.
struct RelevanceRocket
{
    /// The events on, as TestRockets' makers leave them, so that the configuration knows the stage.
    RelevanceRocket() { rocket->enableEvents(); }

    std::unique_ptr<QtRocket::Rocket> rocket = std::make_unique<QtRocket::Rocket>();
    QtRocket::AxialStage* stage = &rocket->addChild(std::make_unique<QtRocket::AxialStage>());
    QtRocket::BodyTube*   aerodynamicComponent =
        &stage->addChild(std::make_unique<QtRocket::BodyTube>());
    QtRocket::TrapezoidFinSet* finSet =
        &aerodynamicComponent->addChild(std::make_unique<QtRocket::TrapezoidFinSet>());
    QtRocket::MassComponent* nonAerodynamicComponent =
        &aerodynamicComponent->addChild(std::make_unique<QtRocket::MassComponent>());
};

[[nodiscard]] bool contains(const std::vector<RocketComponent*>& components,
                            const RocketComponent&               component)
{
    return std::ranges::find(components, &component) != components.end();
}

// Port of CADataTypeTest.aerodynamicComponentsAreRelevantForStabilityData (a BodyTube and a
// MassComponent where Java mocks a component that is aerodynamic and one that is not).
TEST(CADataType, AerodynamicComponentsAreRelevantForStabilityData)
{
    const RelevanceRocket design;
    EXPECT_TRUE(design.aerodynamicComponent->isAerodynamic());
    EXPECT_FALSE(design.nonAerodynamicComponent->isAerodynamic());
    EXPECT_TRUE(CADataType::isComponentRelevantForType(*design.aerodynamicComponent,
                                                       type(CADataTypeId::CP_X)));
    EXPECT_FALSE(CADataType::isComponentRelevantForType(*design.nonAerodynamicComponent,
                                                        type(CADataTypeId::CP_X)));
}

// Port of CADataTypeTest.assemblyTotalsProvidePerInstanceDragData.
TEST(CADataType, AssemblyTotalsProvidePerInstanceDragData)
{
    const RelevanceRocket design;
    EXPECT_TRUE(CADataType::isComponentRelevantForType(*design.rocket,
                                                       type(CADataTypeId::PER_INSTANCE_CD)));
    EXPECT_TRUE(
        CADataType::isComponentRelevantForType(*design.stage, type(CADataTypeId::PER_INSTANCE_CD)));
}

// Port of CADataTypeTest.rollCoefficientsAreAvailableForFinSetsAndAssemblyTotals.
TEST(CADataType, RollCoefficientsAreAvailableForFinSetsAndAssemblyTotals)
{
    const RelevanceRocket design;
    const CADataType&     rollForcing = type(CADataTypeId::ROLL_FORCING_COEFFICIENT);
    EXPECT_TRUE(CADataType::isComponentRelevantForType(*design.finSet, rollForcing));
    EXPECT_TRUE(CADataType::isComponentRelevantForType(*design.rocket, rollForcing));
    EXPECT_TRUE(CADataType::isComponentRelevantForType(*design.stage, rollForcing));
    EXPECT_FALSE(CADataType::isComponentRelevantForType(*design.aerodynamicComponent, rollForcing));
}

// Port of CADataTypeTest.calculateComponentsFiltersByRelevanceForRequestedType (a real rocket
// where Java mocks the configuration; the count of getAllActiveComponents() calls is not ported).
TEST(CADataType, CalculateComponentsFiltersByRelevanceForRequestedType)
{
    const RelevanceRocket               design;
    const std::vector<RocketComponent*> components = CADataType::calculateComponentsForType(
        design.rocket->getSelectedConfiguration(), type(CADataTypeId::CP_X));

    EXPECT_TRUE(contains(components, *design.rocket));
    EXPECT_TRUE(contains(components, *design.stage));
    EXPECT_TRUE(contains(components, *design.finSet));
    EXPECT_TRUE(contains(components, *design.aerodynamicComponent));
    EXPECT_FALSE(contains(components, *design.nonAerodynamicComponent));
}

// Port of CADataTypeTest.calculateComponentsForRollTypesReturnsAssemblyTotalsAndFinSets.
TEST(CADataType, CalculateComponentsForRollTypesReturnsAssemblyTotalsAndFinSets)
{
    const RelevanceRocket               design;
    const std::vector<RocketComponent*> components = CADataType::calculateComponentsForType(
        design.rocket->getSelectedConfiguration(), type(CADataTypeId::ROLL_DAMPING_COEFFICIENT));

    ASSERT_EQ(components.size(), 3U);
    EXPECT_EQ(components.at(0), design.rocket.get());
    EXPECT_EQ(components.at(1), design.stage);
    EXPECT_EQ(components.at(2), design.finSet);
}

// The types as OpenRocket's ComponentAnalysisTypesProbe printed them
// (tools/openrocket-probes/component-analysis-types): name (non-ASCII as an escape), symbol,
// unit group, group, priority and hashCode().
struct TypeCase
{
    CADataTypeId     id;
    std::string_view name;
    std::string_view displayKey;
    std::string_view symbol;
    UnitGroupId      units;
    CADataTypeGroup  group;
    int              priority;
    int              hashCode;
};

// NOLINTBEGIN(modernize-use-designated-initializers): a table printed by the Java probe
constexpr std::array kTypeCases = {
    TypeCase{CADataTypeId::CP_X, "CP", "ComponentAnalysisGeneralTab.TabStability.Col.CP", "CP",
             UnitGroupId::LENGTH, CADataTypeGroup::STABILITY, 10, 3181},
    TypeCase{CADataTypeId::CNA, "<html>C<sub>N<sub>\xCE\xB1</sub></sub>", "", "CNa",
             UnitGroupId::NONE, CADataTypeGroup::STABILITY, 11, -357023271},
    TypeCase{CADataTypeId::PRESSURE_CD, "<html>Pressure C<sub>D</sub>",
             "ComponentAnalysisGeneralTab.dragTableModel.Col.Pressure", "CD,pressure",
             UnitGroupId::NONE, CADataTypeGroup::DRAG, 20, 1015264538},
    TypeCase{CADataTypeId::BASE_CD, "<html>Base C<sub>D</sub>",
             "ComponentAnalysisGeneralTab.dragTableModel.Col.Base", "CD,base", UnitGroupId::NONE,
             CADataTypeGroup::DRAG, 21, 1916949542},
    TypeCase{CADataTypeId::FRICTION_CD, "<html>Friction C<sub>D</sub>",
             "ComponentAnalysisGeneralTab.dragTableModel.Col.friction", "CD,friction",
             UnitGroupId::NONE, CADataTypeGroup::DRAG, 22, 1070089487},
    TypeCase{CADataTypeId::PER_INSTANCE_CD, "<html>Per instance C<sub>D</sub>",
             "ComponentAnalysisGeneralTab.dragTableModel.Col.perInstance", "CD,instance",
             UnitGroupId::NONE, CADataTypeGroup::DRAG, 23, -1293837747},
    TypeCase{CADataTypeId::TOTAL_CD, "<html>Total C<sub>D</sub>",
             "ComponentAnalysisGeneralTab.dragTableModel.Col.total", "CD,total", UnitGroupId::NONE,
             CADataTypeGroup::DRAG, 24, -779523253},
    TypeCase{CADataTypeId::ROLL_FORCING_COEFFICIENT, "Roll forcing coefficient",
             "ComponentAnalysisGeneralTab.rollTableModel.Col.rollforc", "Clf", UnitGroupId::NONE,
             CADataTypeGroup::ROLL, 30, -1034486310},
    TypeCase{CADataTypeId::ROLL_DAMPING_COEFFICIENT, "Roll damping coefficient",
             "ComponentAnalysisGeneralTab.rollTableModel.Col.rolldamp", "Cld", UnitGroupId::NONE,
             CADataTypeGroup::ROLL, 31, 1209977588},
    TypeCase{CADataTypeId::TOTAL_ROLL_COEFFICIENT, "<html>Total C<sub>l</sub>",
             "ComponentAnalysisGeneralTab.rollTableModel.Col.total", "Cl,tot", UnitGroupId::NONE,
             CADataTypeGroup::ROLL, 32, 2025538899},
    TypeCase{CADataTypeId::WIND_DIRECTION, "Wind direction", "CADomainDataType.lbl.winddir", "d",
             UnitGroupId::ANGLE, CADataTypeGroup::DOMAIN_PARAMETER, 0, -1722846873},
    TypeCase{CADataTypeId::AOA, "Angle of attack", "CADomainDataType.lbl.angleofattack", "a",
             UnitGroupId::ANGLE, CADataTypeGroup::DOMAIN_PARAMETER, 1, -1932768860},
    TypeCase{CADataTypeId::MACH, "Mach number", "CADomainDataType.lbl.machnumber", "M",
             UnitGroupId::COEFFICIENT, CADataTypeGroup::DOMAIN_PARAMETER, 2, -565877680},
    TypeCase{CADataTypeId::ROLL_RATE, "Roll rate", "CADomainDataType.lbl.rollrate", "r",
             UnitGroupId::ROLL, CADataTypeGroup::DOMAIN_PARAMETER, 3, 478184099},
};
// NOLINTEND(modernize-use-designated-initializers)

[[nodiscard]] testing::AssertionResult isAsOpenRocket(const TypeCase& expected)
{
    const CADataType& actual = type(expected.id);
    if (actual.getId() == expected.id && actual.getName() == expected.name &&
        actual.toString() == expected.name && actual.getDisplayKey() == expected.displayKey &&
        actual.getSymbol() == expected.symbol && actual.getUnitGroupId() == expected.units &&
        &actual.getUnitGroup() == &QtRocket::unitGroup(expected.units) &&
        actual.getGroup() == expected.group && actual.getPriority() == expected.priority &&
        actual.hashCode() == expected.hashCode &&
        actual.isDomainType() == (expected.group == CADataTypeGroup::DOMAIN_PARAMETER))
    {
        return testing::AssertionSuccess();
    }
    return testing::AssertionFailure()
           << expected.symbol << ": " << actual.getName() << " " << actual.getSymbol() << " "
           << actual.getPriority() << " " << actual.hashCode();
}

[[nodiscard]] testing::AssertionResult allTypesAreAsOpenRocket()
{
    for (const TypeCase& expected : kTypeCases)
    {
        const testing::AssertionResult result = isAsOpenRocket(expected);
        if (!static_cast<bool>(result))
        {
            return result;
        }
    }
    return testing::AssertionSuccess();
}

TEST(CADataType, TheTypesAreOpenRockets)
{
    EXPECT_TRUE(allTypesAreAsOpenRocket());
    EXPECT_EQ(kTypeCases.size(), QtRocket::kCADataTypeCount);
}

TEST(CADataType, AllTypesIsJavasAllTypes)
{
    const std::span<const CADataType* const> all = CADataType::allTypes();
    ASSERT_EQ(all.size(), 10U);
    std::vector<std::string> symbols;
    for (const CADataType* const each : all)
    {
        symbols.push_back(each->getSymbol());
    }
    EXPECT_EQ(QtRocket::Strings::join(" ", symbols),
              "CP CNa CD,pressure CD,base CD,friction CD,instance CD,total Clf Cld Cl,tot");
}

TEST(CADataType, EachTypeIsOneObject)
{
    EXPECT_EQ(&type(CADataTypeId::TOTAL_CD), &type(CADataTypeId::TOTAL_CD));
    EXPECT_EQ(CADataType::allTypes().front(), &type(CADataTypeId::CP_X));
    EXPECT_EQ(type(CADataTypeId::MACH).asDomainType(),
              &QtRocket::CADomainDataType::get(CADataTypeId::MACH));
    EXPECT_EQ(type(CADataTypeId::CP_X).asDomainType(), nullptr);
}

TEST(CADataType, AnUnknownIdIsABug)
{
    EXPECT_THROW(static_cast<void>(CADataType::get(static_cast<CADataTypeId>(14))),
                 QtRocket::BugError);
}

TEST(CADataType, EqualsComparesTheNamesSoATypeEqualsOnlyItself)
{
    EXPECT_TRUE(type(CADataTypeId::CP_X).equals(type(CADataTypeId::CP_X)));
    EXPECT_FALSE(type(CADataTypeId::CP_X).equals(type(CADataTypeId::CNA)));
    EXPECT_FALSE(type(CADataTypeId::TOTAL_CD).equals(type(CADataTypeId::TOTAL_ROLL_COEFFICIENT)));
    // Java's hashCode() is that of the name lower-cased, as for FlightDataType.
    EXPECT_EQ(type(CADataTypeId::CP_X).hashCode(), QtRocket::Strings::javaHashCode("cp"));
}

TEST(CADataType, CompareToSortsByGroupThenPriority)
{
    EXPECT_LT(type(CADataTypeId::ROLL_RATE).compareTo(type(CADataTypeId::CP_X)), 0);
    EXPECT_EQ(type(CADataTypeId::CP_X).compareTo(type(CADataTypeId::CNA)), -1);
    EXPECT_EQ(type(CADataTypeId::TOTAL_CD).compareTo(type(CADataTypeId::PRESSURE_CD)), 4);
    EXPECT_EQ(type(CADataTypeId::CNA).compareTo(type(CADataTypeId::PRESSURE_CD)), -10);
    EXPECT_EQ(type(CADataTypeId::MACH).compareTo(type(CADataTypeId::MACH)), 0);
}

TEST(CADataType, ABranchSortsTheTypesAsJava)
{
    // ComponentAnalysisTypesProbe's SORTED line: getTypes() of a branch given every type in a
    // scrambled order.
    const QtRocket::CADataBranch branch(
        "all", {type(CADataTypeId::TOTAL_ROLL_COEFFICIENT), type(CADataTypeId::ROLL_RATE),
                type(CADataTypeId::TOTAL_CD), type(CADataTypeId::MACH), type(CADataTypeId::CP_X),
                type(CADataTypeId::WIND_DIRECTION), type(CADataTypeId::ROLL_FORCING_COEFFICIENT),
                type(CADataTypeId::PRESSURE_CD), type(CADataTypeId::CNA), type(CADataTypeId::AOA),
                type(CADataTypeId::BASE_CD), type(CADataTypeId::FRICTION_CD),
                type(CADataTypeId::PER_INSTANCE_CD), type(CADataTypeId::ROLL_DAMPING_COEFFICIENT)});
    std::vector<std::string> symbols;
    for (const CADataType* const each : branch.getTypes())
    {
        symbols.push_back(each->getSymbol());
    }
    EXPECT_EQ(QtRocket::Strings::join(" ", symbols),
              "d a M r CP CNa CD,pressure CD,base CD,friction CD,instance CD,total Clf Cld Cl,tot");
}

/// A component class, whether it is aerodynamic, and which of the 14 types (in CADataTypeId
/// order) it is relevant for, as ComponentAnalysisTypesProbe's RELEVANT lines printed them.
struct RelevanceCase
{
    std::string_view name;
    std::unique_ptr<RocketComponent> (*make)();
    bool             aerodynamic;
    std::string_view relevant;
};

template <class C>
[[nodiscard]] std::unique_ptr<RocketComponent> makeComponent()
{
    return std::make_unique<C>();
}

// NOLINTBEGIN(modernize-use-designated-initializers): a table printed by the Java probe
constexpr std::array kRelevanceCases = {
    RelevanceCase{"Rocket", &makeComponent<QtRocket::Rocket>, false, "11111111110000"},
    RelevanceCase{"AxialStage", &makeComponent<QtRocket::AxialStage>, false, "11111111110000"},
    RelevanceCase{"ParallelStage", &makeComponent<QtRocket::ParallelStage>, false,
                  "11111111110000"},
    RelevanceCase{"PodSet", &makeComponent<QtRocket::PodSet>, false, "11111111110000"},
    RelevanceCase{"NoseCone", &makeComponent<QtRocket::NoseCone>, true, "11111110000000"},
    RelevanceCase{"BodyTube", &makeComponent<QtRocket::BodyTube>, true, "11111110000000"},
    RelevanceCase{"Transition", &makeComponent<QtRocket::Transition>, true, "11111110000000"},
    RelevanceCase{"TrapezoidFinSet", &makeComponent<QtRocket::TrapezoidFinSet>, true,
                  "11111111110000"},
    RelevanceCase{"EllipticalFinSet", &makeComponent<QtRocket::EllipticalFinSet>, true,
                  "11111111110000"},
    RelevanceCase{"FreeformFinSet", &makeComponent<QtRocket::FreeformFinSet>, true,
                  "11111111110000"},
    RelevanceCase{"TubeFinSet", &makeComponent<QtRocket::TubeFinSet>, true, "11111110000000"},
    RelevanceCase{"LaunchLug", &makeComponent<QtRocket::LaunchLug>, true, "11111110000000"},
    RelevanceCase{"RailButton", &makeComponent<QtRocket::RailButton>, true, "11111110000000"},
    RelevanceCase{"InnerTube", &makeComponent<QtRocket::InnerTube>, false, "00000000000000"},
    RelevanceCase{"TubeCoupler", &makeComponent<QtRocket::TubeCoupler>, false, "00000000000000"},
    RelevanceCase{"CenteringRing", &makeComponent<QtRocket::CenteringRing>, false,
                  "00000000000000"},
    RelevanceCase{"Bulkhead", &makeComponent<QtRocket::Bulkhead>, false, "00000000000000"},
    RelevanceCase{"EngineBlock", &makeComponent<QtRocket::EngineBlock>, false, "00000000000000"},
    RelevanceCase{"MassComponent", &makeComponent<QtRocket::MassComponent>, false,
                  "00000000000000"},
    RelevanceCase{"ShockCord", &makeComponent<QtRocket::ShockCord>, false, "00000000000000"},
    RelevanceCase{"Parachute", &makeComponent<QtRocket::Parachute>, false, "00000000000000"},
    RelevanceCase{"Streamer", &makeComponent<QtRocket::Streamer>, false, "00000000000000"},
};
// NOLINTEND(modernize-use-designated-initializers)

[[nodiscard]] testing::AssertionResult isRelevantAsInOpenRocket(const RelevanceCase& expected)
{
    const std::unique_ptr<RocketComponent> component = expected.make();
    std::string                            relevant;
    for (std::size_t id = 0; id < QtRocket::kCADataTypeCount; ++id)
    {
        relevant +=
            CADataType::isComponentRelevantForType(*component, type(static_cast<CADataTypeId>(id)))
                ? '1'
                : '0';
    }
    if (relevant == expected.relevant && component->isAerodynamic() == expected.aerodynamic)
    {
        return testing::AssertionSuccess();
    }
    return testing::AssertionFailure()
           << expected.name << ": aerodynamic " << component->isAerodynamic() << ", relevant "
           << relevant << "; OpenRocket: " << expected.relevant;
}

[[nodiscard]] testing::AssertionResult everyClassIsRelevantAsInOpenRocket()
{
    for (const RelevanceCase& expected : kRelevanceCases)
    {
        const testing::AssertionResult result = isRelevantAsInOpenRocket(expected);
        if (!static_cast<bool>(result))
        {
            return result;
        }
    }
    return testing::AssertionSuccess();
}

TEST(CADataType, EveryComponentClassIsRelevantAsInOpenRocket)
{
    EXPECT_TRUE(everyClassIsRelevantAsInOpenRocket());
}

/// The names of calculateComponentsForType(), joined by ", ".
[[nodiscard]] std::string componentNamesFor(const QtRocket::FlightConfiguration& configuration,
                                            CADataTypeId                         id)
{
    std::vector<std::string> names;
    for (const RocketComponent* const component :
         CADataType::calculateComponentsForType(configuration, type(id)))
    {
        names.push_back(component->getName());
    }
    return QtRocket::Strings::join(", ", names);
}

TEST(CADataType, CalculateComponentsForTheEstesAlphaIII)
{
    // ComponentAnalysisTypesProbe's COMPONENTS lines, for TestRockets.makeEstesAlphaIII().
    const QtRocket::Test::TestEstesAlphaIII alpha;
    const QtRocket::FlightConfiguration& configuration = alpha.rocket->getSelectedConfiguration();
    const std::string                    aerodynamic =
        "Estes Alpha III / Code Verification Rocket, Stage, Nose Cone, "
        "Body Tube, 3 Fin Set, Launch Lugs";
    const std::string roll = "Estes Alpha III / Code Verification Rocket, Stage, 3 Fin Set";
    EXPECT_EQ(componentNamesFor(configuration, CADataTypeId::CP_X), aerodynamic);
    EXPECT_EQ(componentNamesFor(configuration, CADataTypeId::CNA), aerodynamic);
    EXPECT_EQ(componentNamesFor(configuration, CADataTypeId::PRESSURE_CD), aerodynamic);
    EXPECT_EQ(componentNamesFor(configuration, CADataTypeId::TOTAL_CD), aerodynamic);
    EXPECT_EQ(componentNamesFor(configuration, CADataTypeId::ROLL_FORCING_COEFFICIENT), roll);
    EXPECT_EQ(componentNamesFor(configuration, CADataTypeId::TOTAL_ROLL_COEFFICIENT), roll);
    EXPECT_EQ(componentNamesFor(configuration, CADataTypeId::MACH), "");
    EXPECT_EQ(componentNamesFor(configuration, CADataTypeId::WIND_DIRECTION), "");
}

}  // namespace

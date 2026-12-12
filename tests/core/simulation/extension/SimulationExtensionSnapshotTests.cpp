// SimulationExtensionSnapshot, QtRocket's record of a simulation's extensions (the fix of
// OpenRocket bug 136). No JUnit test exists for it: the comparison is OpenRocket's
// Simulation.simulationExtensionsEqual() and configEqual() (document/Simulation.java:927-956,
// :1012-1028) and LandingDispersionAnalysisCache's ExtensionState (swing gui/simulation/
// LandingDispersionAnalysisCache.java:115-204), read from the Java source.

#include "QtRocket/simulation/extension/SimulationExtensionSnapshot.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/simulation/SimulationConditions.h"
#include "QtRocket/simulation/extension/AbstractSimulationExtension.h"
#include "QtRocket/simulation/extension/SimulationExtension.h"
#include "QtRocket/util/Config.h"

namespace
{

using QtRocket::AbstractSimulationExtension;
using QtRocket::SimulationConditions;
using QtRocket::SimulationExtension;
using QtRocket::SimulationExtensionSnapshot;

using Extensions = std::vector<std::shared_ptr<SimulationExtension>>;

/// An extension of the id it is given, whose configuration a test sets.
class Configured final : public AbstractSimulationExtension
{
public:
    explicit Configured(std::string id = "test.Configured")
      : AbstractSimulationExtension(std::move(id))
    {
    }

    void initialize(SimulationConditions& /*conditions*/) override { }

    [[nodiscard]] std::unique_ptr<SimulationExtension> clone() const override
    {
        return std::make_unique<Configured>(*this);
    }

    void putString(std::string_view key, std::string_view value)
    {
        m_config.put(key, std::string{value});
    }
    void putInteger(std::string_view key, std::int32_t value) { m_config.put(key, value); }
    void putDouble(std::string_view key, double value) { m_config.put(key, value); }
};

/// A configured extension of the id @p id with "k" = "v".
[[nodiscard]] std::shared_ptr<Configured> withKv(std::string id = "test.Configured")
{
    auto extension = std::make_shared<Configured>(std::move(id));
    extension->putString("k", "v");
    return extension;
}

/// The entry at @p index of @p snapshot; an empty one, with a test failure, when it records a
/// null extension.
[[nodiscard]] SimulationExtensionSnapshot::Entry entryAt(
    const SimulationExtensionSnapshot& snapshot, std::size_t index)
{
    const std::optional<SimulationExtensionSnapshot::Entry>& entry = snapshot.entries().at(index);
    if (!entry.has_value())
    {
        ADD_FAILURE() << "a null extension at " << index;
        return {};
    }
    return *entry;
}

TEST(SimulationExtensionSnapshot, AnEmptySnapshotMatchesAnEmptyList)
{
    const SimulationExtensionSnapshot empty;
    EXPECT_TRUE(empty.empty());
    EXPECT_EQ(empty.size(), 0U);
    EXPECT_TRUE(empty.matches({}));
    EXPECT_TRUE(SimulationExtensionSnapshot(Extensions{}) == empty);
    EXPECT_FALSE(empty.matches(Extensions{withKv()}));
}

TEST(SimulationExtensionSnapshot, RecordsTheIdsAndCopiesOfTheConfigurationsInOrder)
{
    const auto                        first  = withKv("test.First");
    const auto                        second = std::make_shared<Configured>("test.Second");
    const SimulationExtensionSnapshot snapshot(Extensions{first, second});
    ASSERT_EQ(snapshot.size(), 2U);
    EXPECT_EQ(entryAt(snapshot, 0).id, "test.First");
    EXPECT_EQ(entryAt(snapshot, 0).config.getString("k", "?"), "v");
    EXPECT_EQ(entryAt(snapshot, 1).id, "test.Second");
    EXPECT_TRUE(entryAt(snapshot, 1).config.keySet().empty());

    // A copy: configuring the extension afterwards leaves the snapshot as it was.
    first->putString("k", "w");
    EXPECT_EQ(entryAt(snapshot, 0).config.getString("k", "?"), "v");
    EXPECT_FALSE(snapshot.matches(Extensions{first, second}));
}

TEST(SimulationExtensionSnapshot, MatchesTheSameExtensionsAndTheirClones)
{
    const auto                        extension = withKv();
    const SimulationExtensionSnapshot snapshot(Extensions{extension});
    EXPECT_TRUE(snapshot.matches(Extensions{extension})) << "the same object";
    EXPECT_TRUE(snapshot.matches(Extensions{extension->clone()})) << "identity does not count";
    EXPECT_TRUE(snapshot.matches(Extensions{withKv()})) << "another object, the same configuration";
}

TEST(SimulationExtensionSnapshot, ADifferentConfigurationDoesNotMatch)
{
    const auto                        extension = withKv();
    const SimulationExtensionSnapshot snapshot(Extensions{extension});

    const auto otherValue = std::make_shared<Configured>();
    otherValue->putString("k", "w");
    EXPECT_FALSE(snapshot.matches(Extensions{otherValue}));

    const auto anotherKey = withKv();
    anotherKey->putString("l", "v");
    EXPECT_FALSE(snapshot.matches(Extensions{anotherKey})) << "a key more";

    EXPECT_FALSE(snapshot.matches(Extensions{std::make_shared<Configured>()})) << "a key less";
}

TEST(SimulationExtensionSnapshot, TheValuesCompareWithTheirJavaTypes)
{
    // Objects.equals() of the stored objects: the Integer 5 is not the Double 5.0.
    const auto integer = std::make_shared<Configured>();
    integer->putInteger("n", 5);
    const auto real = std::make_shared<Configured>();
    real->putDouble("n", 5.0);
    const SimulationExtensionSnapshot snapshot(Extensions{integer});
    EXPECT_FALSE(snapshot.matches(Extensions{real}));
    EXPECT_TRUE(snapshot.matches(Extensions{integer->clone()}));
}

TEST(SimulationExtensionSnapshot, TheOrderOfTheKeysDoesNotCount)
{
    // configEqual() compares the key sets, whatever order the keys were put in.
    const auto ab = std::make_shared<Configured>();
    ab->putString("a", "1");
    ab->putString("b", "2");
    const auto ba = std::make_shared<Configured>();
    ba->putString("b", "2");
    ba->putString("a", "1");
    EXPECT_TRUE(SimulationExtensionSnapshot(Extensions{ab}).matches(Extensions{ba}));
}

TEST(SimulationExtensionSnapshot, TheIdTheNumberAndTheOrderOfTheExtensionsCount)
{
    const auto                        first  = withKv("test.First");
    const auto                        second = withKv("test.Second");
    const SimulationExtensionSnapshot snapshot(Extensions{first, second});
    EXPECT_TRUE(snapshot.matches(Extensions{first, second}));
    EXPECT_FALSE(snapshot.matches(Extensions{second, first})) << "another order";
    EXPECT_FALSE(snapshot.matches(Extensions{first})) << "one less";
    EXPECT_FALSE(snapshot.matches(Extensions{first, second, withKv("test.Third")})) << "one more";
    EXPECT_FALSE(snapshot.matches(Extensions{first, withKv("test.Other")})) << "another id";
}

TEST(SimulationExtensionSnapshot, ANullExtensionMatchesOnlyANullExtension)
{
    // Java's simulationExtensionsEqual(): extA == extB for two nulls, false for one.
    const SimulationExtensionSnapshot snapshot(Extensions{nullptr});
    ASSERT_EQ(snapshot.size(), 1U);
    EXPECT_FALSE(snapshot.entries()[0].has_value());
    EXPECT_TRUE(snapshot.matches(Extensions{nullptr}));
    EXPECT_FALSE(snapshot.matches(Extensions{withKv()}));
    EXPECT_FALSE(SimulationExtensionSnapshot(Extensions{withKv()}).matches(Extensions{nullptr}));
}

TEST(SimulationExtensionSnapshot, TwoSnapshotsAreEqualWhenTheyRecordTheSameExtensions)
{
    const auto                        extension = withKv();
    const SimulationExtensionSnapshot snapshot(Extensions{extension, nullptr});
    EXPECT_TRUE(snapshot == SimulationExtensionSnapshot(Extensions{withKv(), nullptr}));
    EXPECT_FALSE(snapshot == SimulationExtensionSnapshot(Extensions{withKv(), withKv()}));
    EXPECT_FALSE(snapshot ==
                 SimulationExtensionSnapshot(Extensions{withKv("test.Other"), nullptr}));
    EXPECT_FALSE(snapshot == SimulationExtensionSnapshot(Extensions{withKv()}));
    extension->putString("k", "w");
    EXPECT_FALSE(snapshot == SimulationExtensionSnapshot(Extensions{extension, nullptr}));
}

}  // namespace

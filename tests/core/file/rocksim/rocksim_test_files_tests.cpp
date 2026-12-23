// The RockSim design files in tests/data/rkt: OpenRocket's ten RockSim test files
// (core/src/test/resources/file/rocksim/importt/, which its JUnit tests of the RockSim import read)
// and its own RockSim export test-writing/apocdecals.rkt, copied byte for byte for the tests of
// QtRocket's RockSim import. tests/data/rkt/README.md lists where each file comes from, what it
// covers and what OpenRocket makes of it.
//
// What is checked here is that the files are the recorded ones: every file is there with its size
// and its SHA-256 (.gitattributes keeps a checkout from converting their line ends), the directory
// holds no other file, and each file is what the import's tests count on: ASCII with '\n' line
// ends, the root element <RockSimDocument> at the first byte (no byte-order mark, no XML
// declaration: OpenRocket's GeneralRocketLoader looks for "<RockSimDoc" there), the recorded
// <FileVersion>, and the end tag of the root at the end, with or without a final line end. No
// design is loaded here.

#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <format>
#include <ostream>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/util/FileIo.h"
#include "QtRocket/util/Sha256.h"
#include "TestPaths.h"

namespace
{

/// A file of tests/data/rkt, as tests/data/rkt/README.md records it.
struct RockSimTestFile
{
    std::string_view name;
    /// The path of the file in OpenRocket's repository at 5f164fd0e.
    std::string_view openRocketPath;
    std::size_t      size;
    std::string_view sha256;
    /// The text of the file's <FileVersion> element.
    std::string_view fileVersion;
    /// Whether the end tag of the root is followed by a '\n'.
    bool finalLineEnd;
};

/// GoogleTest prints the parameter of a test with this, and ctest names the test by it: the file
/// name says it all.
// NOLINTNEXTLINE(readability-identifier-naming): the name GoogleTest looks for
void PrintTo(const RockSimTestFile& file, std::ostream* out)
{
    *out << file.name;
}

constexpr std::array<RockSimTestFile, 11> kRockSimTestFiles{{
    {.name           = "BodyTubeChildrenTest.rkt",
     .openRocketPath = "core/src/test/resources/file/rocksim/importt/BodyTubeChildrenTest.rkt",
     .size           = 24481,
     .sha256         = "dfb8b976f12a2d3d185a502347226ed098f9339635b45c35dc674a9e2e398d72",
     .fileVersion    = "4",
     .finalLineEnd   = false},
    {.name           = "FinsOnTransitions.rkt",
     .openRocketPath = "core/src/test/resources/file/rocksim/importt/FinsOnTransitions.rkt",
     .size           = 15546,
     .sha256         = "88465f41883ab4561d624f6995401053bfa61745e103c02f4f33af3b6f6387ec",
     .fileVersion    = "4",
     .finalLineEnd   = true},
    {.name           = "PodFins.rkt",
     .openRocketPath = "core/src/test/resources/file/rocksim/importt/PodFins.rkt",
     .size           = 20334,
     .sha256         = "bec7c00c18c0204e3a0fe3245d96f7184e3b5e70d1193d704e4895c39bd548b9",
     .fileVersion    = "4",
     .finalLineEnd   = true},
    {.name           = "PodTest.rkt",
     .openRocketPath = "core/src/test/resources/file/rocksim/importt/PodTest.rkt",
     .size           = 40493,
     .sha256         = "3beec356a7062e969fc7c630c70babef7dd93a6bbdc67a2a537e00bc9987edd9",
     .fileVersion    = "4",
     .finalLineEnd   = true},
    {.name           = "rocksimTestRocket1.rkt",
     .openRocketPath = "core/src/test/resources/file/rocksim/importt/rocksimTestRocket1.rkt",
     .size           = 25990,
     .sha256         = "67e87cce6f1f549c20d0cf75478c8870c72135e990f5801043a76557390dc35d",
     .fileVersion    = "3",
     .finalLineEnd   = true},
    {.name           = "rocksimTestRocket2.rkt",
     .openRocketPath = "core/src/test/resources/file/rocksim/importt/rocksimTestRocket2.rkt",
     .size           = 49605,
     .sha256         = "44e50a474b140870ac0329d6dd7f5a33f551928e9afd19eb0a5c1e38d7beddec",
     .fileVersion    = "3",
     .finalLineEnd   = true},
    {.name           = "rocksimTestRocket3.rkt",
     .openRocketPath = "core/src/test/resources/file/rocksim/importt/rocksimTestRocket3.rkt",
     .size           = 60924,
     .sha256         = "a889996e6da2ad48cced551ed498f13f95bba9e353939cfc713e030722c94f6a",
     .fileVersion    = "3",
     .finalLineEnd   = true},
    {.name           = "SubAssemblyTest.rkt",
     .openRocketPath = "core/src/test/resources/file/rocksim/importt/SubAssemblyTest.rkt",
     .size           = 53342,
     .sha256         = "76c990f6552c0c804cd1aeb61a5f13926cbfe81b0213d95ae00bff03fd7f97f7",
     .fileVersion    = "4",
     .finalLineEnd   = true},
    {.name           = "TubeFins1.rkt",
     .openRocketPath = "core/src/test/resources/file/rocksim/importt/TubeFins1.rkt",
     .size           = 38490,
     .sha256         = "d21981ec175c9ad286d48da09283da15ba63026973620c69cf2edbe2a9720a5d",
     .fileVersion    = "4",
     .finalLineEnd   = true},
    {.name           = "TubeFins2.rkt",
     .openRocketPath = "core/src/test/resources/file/rocksim/importt/TubeFins2.rkt",
     .size           = 38490,
     .sha256         = "5f1e5044e62615714b1a4529e7463d88afb9afc57069f5ed1614156cff0df3eb",
     .fileVersion    = "4",
     .finalLineEnd   = true},
    {.name           = "apocdecals.rkt",
     .openRocketPath = "test-writing/apocdecals.rkt",
     .size           = 44215,
     .sha256         = "2df48e22fd96706664ab54f01641191c16cfe965656c646dde64b463cc438f2f",
     .fileVersion    = "4",
     .finalLineEnd   = false},
}};

[[nodiscard]] std::filesystem::path rktDir()
{
    return QtRocket::Test::testDataDir() / "rkt";
}

/// The text of the file @p file; empty, after a test failure, when it cannot be read.
[[nodiscard]] std::string textOf(const RockSimTestFile& file)
{
    const auto bytes = QtRocket::readFile(rktDir() / file.name);
    if (!bytes)
    {
        ADD_FAILURE() << file.name << ": " << bytes.error().toString();
        return {};
    }
    return QtRocket::bytesToString(*bytes);
}

/// The SHA-256 of the file @p file, as lower-case hex; empty, after a test failure, when it cannot
/// be read.
[[nodiscard]] std::string sha256Of(const RockSimTestFile& file)
{
    const auto bytes = QtRocket::readFile(rktDir() / file.name);
    if (!bytes)
    {
        ADD_FAILURE() << file.name << ": " << bytes.error().toString();
        return {};
    }
    return QtRocket::sha256Hex(*bytes);
}

/// The bytes of @p text that are no ASCII character or are a carriage return, as "<offset>:<hex>"
/// (the first ten); empty when there is none.
[[nodiscard]] std::vector<std::string> nonAsciiOrCarriageReturns(std::string_view text)
{
    std::vector<std::string> found;
    for (std::size_t i = 0; i < text.size() && found.size() < 10; ++i)
    {
        const auto byte = static_cast<unsigned char>(text[i]);
        if (byte >= 0x80U || byte == '\r')
        {
            found.push_back(std::format("{}:{:02x}", i, byte));
        }
    }
    return found;
}

/// The text of the first <FileVersion> element of @p text; "(none)" when there is none.
[[nodiscard]] std::string fileVersionOf(std::string_view text)
{
    constexpr std::string_view kStart = "<FileVersion>";
    const std::size_t          start  = text.find(kStart);
    if (start == std::string_view::npos)
    {
        return "(none)";
    }
    const std::size_t from = start + kStart.size();
    const std::size_t end  = text.find('<', from);
    return std::string{text.substr(from, end == std::string_view::npos ? end : end - from)};
}

class RockSimTestFiles : public ::testing::TestWithParam<RockSimTestFile>
{ };

TEST_P(RockSimTestFiles, IsTheRecordedFile)
{
    const RockSimTestFile& file = GetParam();
    EXPECT_EQ(textOf(file).size(), file.size);
    EXPECT_EQ(sha256Of(file), file.sha256);
}

TEST_P(RockSimTestFiles, IsAsciiWithLineFeedLineEnds)
{
    EXPECT_EQ(nonAsciiOrCarriageReturns(textOf(GetParam())), std::vector<std::string>{});
}

TEST_P(RockSimTestFiles, StartsWithTheRootElementAtTheFirstByte)
{
    const std::string text = textOf(GetParam());
    // GeneralRocketLoader.java:43 and :217-222: the first 11 bytes must be "<RockSimDoc".
    EXPECT_EQ(text.substr(0, 11), "<RockSimDoc");
    EXPECT_TRUE(text.starts_with("<RockSimDocument>\n"));
}

TEST_P(RockSimTestFiles, HoldsTheRecordedFileVersion)
{
    EXPECT_EQ(fileVersionOf(textOf(GetParam())), GetParam().fileVersion);
}

TEST_P(RockSimTestFiles, EndsWithTheEndTagOfTheRoot)
{
    const RockSimTestFile& file = GetParam();
    const std::string      end  = file.finalLineEnd ? "</RockSimDocument>\n" : "</RockSimDocument>";
    EXPECT_TRUE(textOf(file).ends_with(end)) << "a file cut short, or another final line end";
}

TEST_P(RockSimTestFiles, ComesFromOpenRocketsTestResourcesOrItsWriterTests)
{
    const RockSimTestFile& file = GetParam();
    const std::string      name{file.name};
    EXPECT_TRUE(file.openRocketPath == "core/src/test/resources/file/rocksim/importt/" + name ||
                file.openRocketPath == "test-writing/" + name)
        << file.openRocketPath;
}

/// The test name of a file: its name without the extension.
[[nodiscard]] std::string rockSimTestFileTestName(
    const ::testing::TestParamInfo<RockSimTestFile>& param)
{
    return std::string{param.param.name.substr(0, param.param.name.rfind('.'))};
}

INSTANTIATE_TEST_SUITE_P(Files, RockSimTestFiles, ::testing::ValuesIn(kRockSimTestFiles),
                         rockSimTestFileTestName);

// The table is the directory: a file that is added without its size and hash, or one that is
// removed, fails here (and tests/data/rkt/README.md has to follow).
TEST(RockSimTestFilesDirectory, HoldsTheRecordedFilesAndNoOther)
{
    std::vector<std::string> found;
    for (const auto& entry : std::filesystem::directory_iterator(rktDir()))
    {
        const std::string name = entry.path().filename().string();
        if (name != "README.md" && name != ".gitattributes")
        {
            found.push_back(name);
        }
    }
    std::ranges::sort(found);
    std::vector<std::string> recorded;
    recorded.reserve(kRockSimTestFiles.size());
    for (const RockSimTestFile& file : kRockSimTestFiles)
    {
        recorded.emplace_back(file.name);
    }
    std::ranges::sort(recorded);
    EXPECT_EQ(found, recorded);
    EXPECT_TRUE(std::filesystem::is_regular_file(rktDir() / "README.md"));
    EXPECT_TRUE(std::filesystem::is_regular_file(rktDir() / ".gitattributes"));
}

TEST(RockSimTestFilesDirectory, TheTenImportFilesAreOpenRocketsTestResources)
{
    // RockSimLoaderTest's ten files: 367,695 bytes together (plan 15.1).
    std::size_t total = 0;
    std::size_t count = 0;
    for (const RockSimTestFile& file : kRockSimTestFiles)
    {
        if (file.openRocketPath.starts_with("core/src/test/resources/"))
        {
            total += file.size;
            ++count;
        }
    }
    EXPECT_EQ(count, 10U);
    EXPECT_EQ(total, 367695U);
}

}  // namespace

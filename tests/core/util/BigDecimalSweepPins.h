#pragma once

// What OpenRocket's own CAParameterSweep.generateSweepValues() gives (core componentanalysis), as
// tools/openrocket-probes/big-decimal printed it (BigDecimalProbe's SWEEP lines, pinned by hand):
// tests/core/util/BigDecimalTests.cpp holds BigDecimal's rounding to them, and
// tests/core/componentanalysis/CAParameterSweepTests.cpp holds CAParameterSweep's. Test-only.

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "QtRocket/util/Sha256.h"

namespace QtRocket::Test
{

/// A sweep of CAParameterSweep.generateSweepValues() as BigDecimalProbe printed it: its bounds and
/// step (bits), the scale determineScale() gave, the number of values and the SHA-256 digest of
/// their bits (eight bytes each, big-endian).
struct SweepCase
{
    std::string_view name;
    std::uint64_t    minBits;
    std::uint64_t    maxBits;
    std::uint64_t    deltaBits;
    std::int32_t     scale;
    std::size_t      count;
    std::string_view digest;
};

// BigDecimalProbe's SWEEP lines: the four default ranges of the component analysis' domain types
// (wind direction, Mach number, angle of attack and roll rate), the same at their smallest steps,
// and others a user can set (the step sizes typed in degrees go through the angle unit).
// NOLINTBEGIN(modernize-use-designated-initializers): a table printed by the Java probe
inline constexpr std::array kSweepCases = {
    SweepCase{"wind-direction", 0x0000000000000000ULL, 0x401921fb54442d18ULL, 0x3fbacee9f37bebd5ULL,
              10, 61, "616ec12b4031e64b6da0645d712d79c227e2c1550afbe139b8727b118ecc0af0"},
    SweepCase{"mach", 0x0000000000000000ULL, 0x4014000000000000ULL, 0x3f9999999999999aULL, 3, 201,
              "8eb50b877685689ce830f601192212e12098e50fa08cb04ba6a0b35c33c6f14c"},
    SweepCase{"aoa", 0x0000000000000000ULL, 0x400921fb54442d18ULL, 0x3fbacee9f37bebd5ULL, 10, 31,
              "042244e9e9609f14eaf95f8785c578168b1cadfddee5db3c0a5afc92ca157c75"},
    SweepCase{"roll-rate", 0xc05f6a7a2955385eULL, 0x405f6a7a2955385eULL, 0x400921fb54442d18ULL, 10,
              81, "e10312a52a0900f1a2050ab34c8e08adf37933adec7bf3db7ac64cea5584e2af"},
    SweepCase{"wind-direction-fine", 0x0000000000000000ULL, 0x401921fb54442d18ULL,
              0x3f5c987103b761f5ULL, 10, 3601,
              "9c1e205b9e6fd6d0b61549150317bf50174917045ce42022e3645aebbb5c1c83"},
    SweepCase{"mach-fine", 0x0000000000000000ULL, 0x4014000000000000ULL, 0x3f50624dd2f1a9fcULL, 3,
              5001, "b8138d5f9e681a3f4fe23fb7e4423d9361bc238dc635790a205f96808edb4ba0"},
    SweepCase{"roll-rate-fine", 0xc05f6a7a2955385eULL, 0x405f6a7a2955385eULL, 0x3fd41b2f769cf0e0ULL,
              10, 801, "b123dffc6ddd223d86faf9f23d1379670ad4d62e863c5bd347bd808572eb95fa"},
    SweepCase{"mach-quarter", 0x0000000000000000ULL, 0x4000000000000000ULL, 0x3fd0000000000000ULL,
              2, 9, "bb82bfd1501bd008d49eef87344a389e7573c93cfd445a0cbd5c6d6f7ffa4e71"},
    SweepCase{"aoa-half-degree", 0x0000000000000000ULL, 0x3fc657184ae74487ULL,
              0x3f81df46a2529d39ULL, 10, 21,
              "70c915508a93a411e3c828beee016d902ba573fe57c876bc45c65790144b9358"},
    SweepCase{"wind-degree", 0x0000000000000000ULL, 0x3ff921fb54442d18ULL, 0x3f91df46a2529d39ULL,
              10, 91, "44f97e92521e72d39b77cacb5111f5dd8f3b955de1e941ef188cbd21fbc780bd"},
    SweepCase{"step-1.5", 0x3fd3333333333333ULL, 0x4013333333333333ULL, 0x3ff8000000000000ULL, 1, 4,
              "f484d632eb8e537ef2e1660134d27df0758baecd065791ad60d12688e205e3db"},
    SweepCase{"tiny-step", 0x0000000000000000ULL, 0x3da5fd7fe1796495ULL, 0x3d719799812dea11ULL, 10,
              11, "10eef285deef7a4b7c82b22aa53589b7833df29de3814649c772bbd5c832f365"},
    SweepCase{"symmetric", 0xbff0cccccccccccdULL, 0x3ff0cccccccccccdULL, 0x3fc3333333333333ULL, 2,
              15, "18451289f9ca5cf1a4d389e89f591d3f1a8218ab1b0a9a4ece1e6347cc41eb27"},
    SweepCase{"step-0.1", 0x0000000000000000ULL, 0x4008000000000000ULL, 0x3fb999999999999aULL, 1,
              31, "82fdc442095ebc8d6993b8b241989ec85edab9b571cc6557a55d21e7ae344a0d"},
    SweepCase{"step-0.3", 0x3fb999999999999aULL, 0x4000000000000000ULL, 0x3fd3333333333333ULL, 1, 7,
              "cf4fc8de5365421bfad23a3524a693242d8cc02f56b4da8ccec7765c95a991a2"},
    SweepCase{"empty-delta", 0x0000000000000000ULL, 0x3ff0000000000000ULL, 0x0000000000000000ULL, 0,
              0, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"},
    SweepCase{"empty-range", 0x3ff0000000000000ULL, 0x0000000000000000ULL, 0x3fb999999999999aULL, 1,
              0, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"},
    SweepCase{"one-point", 0x3fe0000000000000ULL, 0x3fe0000000000000ULL, 0x3fb999999999999aULL, 1,
              1, "ace5732151a42e3c2ce91e039d0bd2d3a86dce1bccb6b874852b1aaa7f01d3bd"},
};
// NOLINTEND(modernize-use-designated-initializers)

/// One value of a sweep of kSweepCases as BigDecimalProbe printed it.
struct SweepValueCase
{
    std::string_view name;
    std::size_t      index;
    std::uint64_t    bits;
};

// Some of BigDecimalProbe's SWEEP value lines: the first three and the last three values of the
// default ranges.
// NOLINTBEGIN(modernize-use-designated-initializers): a table printed by the Java probe
inline constexpr std::array kSweepValueCases = {
    SweepValueCase{"wind-direction", 1, 0x3fbacee9f3664e1aULL},   // 0.1047197551
    SweepValueCase{"wind-direction", 2, 0x3fcacee9f3664e1aULL},   // 0.2094395102
    SweepValueCase{"wind-direction", 58, 0x40184b8404a79ca1ULL},  // 6.0737457969
    SweepValueCase{"wind-direction", 59, 0x4018b6bfac76eda7ULL},  // 6.1784655521
    SweepValueCase{"wind-direction", 60, 0x401921fb544486e0ULL},  // 6.2831853072
    SweepValueCase{"mach", 0, 0x0000000000000000ULL},             // 0.0
    SweepValueCase{"mach", 1, 0x3f9999999999999aULL},             // 0.025
    SweepValueCase{"mach", 198, 0x4013cccccccccccdULL},           // 4.95
    SweepValueCase{"mach", 199, 0x4013e66666666666ULL},           // 4.975
    SweepValueCase{"mach", 200, 0x4014000000000000ULL},           // 5.0
    SweepValueCase{"aoa", 28, 0x4007750cb50e21feULL},             // 2.9321531434
    SweepValueCase{"aoa", 29, 0x40084b8404a9546fULL},             // 3.0368728985
    SweepValueCase{"aoa", 30, 0x400921fb544486e0ULL},             // 3.1415926536
    SweepValueCase{"roll-rate", 0, 0xc05f6a7a29553aa4ULL},        // -125.6637061436
    SweepValueCase{"roll-rate", 1, 0xc05ea16a4eb3166dULL},        // -122.52211349
    SweepValueCase{"roll-rate", 80, 0x405f6a7a29553aa4ULL},       // 125.6637061436
    SweepValueCase{"aoa-half-degree", 1, 0x3f81df46a3b2b50fULL},  // 0.0087266463
    SweepValueCase{"step-1.5", 1, 0x3ffccccccccccccdULL},         // 1.8
    SweepValueCase{"tiny-step", 10, 0x0000000000000000ULL},       // 0.0
    SweepValueCase{"symmetric", 1, 0xbfeccccccccccccdULL},        // -0.9
    SweepValueCase{"step-0.3", 6, 0x3ffe666666666666ULL},         // 1.9
};
// NOLINTEND(modernize-use-designated-initializers)

/// The SHA-256 digest of @p values as BigDecimalProbe takes it: eight bytes of bits each,
/// big-endian (Java's ByteBuffer).
[[nodiscard]] inline std::string sweepValuesDigest(std::span<const double> values)
{
    std::vector<std::byte> bytes;
    bytes.reserve(values.size() * 8);
    for (const double value : values)
    {
        const auto bits = std::bit_cast<std::uint64_t>(value);
        for (int shift = 56; shift >= 0; shift -= 8)
        {
            bytes.push_back(static_cast<std::byte>((bits >> shift) & 0xffU));
        }
    }
    return sha256Hex(bytes);
}

/// The sweep of kSweepCases named @p name, or null.
[[nodiscard]] inline const SweepCase* sweepCaseNamed(std::string_view name)
{
    for (const SweepCase& sweep : kSweepCases)
    {
        if (sweep.name == name)
        {
            return &sweep;
        }
    }
    return nullptr;
}

}  // namespace QtRocket::Test

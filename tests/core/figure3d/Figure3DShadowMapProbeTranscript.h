#pragma once

#include <array>
#include <string_view>

namespace QtRocket::Test
{

/// What the probe tools/openrocket-probes/figure3d-shadow-map (Figure3DShadowMapProbe) printed:
/// its expected.txt, line by line and verbatim, pinned by hand. figure3d_shadow_map_probe_tests.cpp
/// compares ShadowPassState::fitLightSpaceMatrix() with it. When the probe changes, regenerate the
/// lines from expected.txt mechanically (each line becomes R"~(<line>)~", in its order) and set the
/// count.
// clang-format off
inline constexpr std::array<std::string_view, 8> kFigure3DShadowMapProbeTranscript{
    R"~(example_a_simple_model_rocket 1024 true 14 3e14fb05 be036117 bd0b5949 00000000 00000000 3e036117 bd8b5948 00000000 be14fb05 be036117 bd0b5948 00000000 bf2770db 3f1686d9 be1baf70 3f800000)~",
    R"~(example_a_simple_model_rocket 2048 true 14 3e14fb05 be036117 bd0b5949 00000000 00000000 3e036117 bd8b5948 00000000 be14fb05 be036117 bd0b5948 00000000 bf27b0dc 3f16c6d9 be1baf70 3f800000)~",
    R"~(example_parallel_booster_staging 1024 true 28 3d801023 bd6adb36 bd0a8073 00000000 00000000 3d6adb36 bd8a8072 00000000 bd801023 bd6adb35 bd0a8072 00000000 bf3b7ea8 3f342c6f 3edff7a0 3f800000)~",
    R"~(example_parallel_booster_staging 2048 true 28 3d801023 bd6adb36 bd0a8073 00000000 00000000 3d6adb36 bd8a8072 00000000 bd801023 bd6adb35 bd0a8072 00000000 bf3bbea9 3f342c6f 3edff7a0 3f800000)~",
    R"~(example_pods_airframes_and_winglets 1024 true 26 3e0a9309 bdfcbcc6 bd0b5949 00000000 00000000 3dfcbcc6 bd8b5948 00000000 be0a9309 bdfcbcc6 bd0b5948 00000000 bf2b1739 3f18d824 bdf3cc20 3f800000)~",
    R"~(example_pods_airframes_and_winglets 2048 true 26 3e0a9309 bdfcbcc6 bd0b5949 00000000 00000000 3dfcbcc6 bd8b5948 00000000 be0a9309 bdfcbcc6 bd0b5948 00000000 bf2ad739 3f189825 bdf3cc20 3f800000)~",
    R"~(example_three_stage_low_power_rocket 1024 true 33 3df691ba bddf5d1f bd0b5947 00000000 00000000 3ddf5d1f bd8b5947 00000000 bdf691b8 bddf5d21 bd0b5947 00000000 bf371937 3f29446e bd3fe000 3f800000)~",
    R"~(example_three_stage_low_power_rocket 2048 true 33 3df691ba bddf5d1f bd0b5947 00000000 00000000 3ddf5d1f bd8b5947 00000000 bdf691b8 bddf5d21 bd0b5947 00000000 bf36d937 3f29846f bd3fe000 3f800000)~",
};
// clang-format on

}  // namespace QtRocket::Test

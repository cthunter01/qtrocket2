#pragma once

// OpenRocket's Edit > Select > Components of same color (RocketActions.SelectSameColorAction) of
// every massive component of the 66 designs of the exit suite OpenDesignsExitGolden
// (OpenDesigns.h), pinned by hand for its test SelectsTheComponentsOfTheSameColorAsOpenRocket
// (open_designs_exit_tests.cpp, plan 12.6's E2) from the transcript of
// tools/openrocket-probes/same-color-selection (SameColorSelectionProbe, OpenRocket 5f164fd0e):
// its G lines, one per design, in the suite's order.
//
// The probe selects each massive component alone, performs the action and prints the selection it
// leaves (its S lines): the component, then every other component whose appearance has the same
// state (its own, or the default) and the same paint (red, green and blue; DefaultAppearance's for
// a component without one), in tree order (the rocket's pre-order, the Rocket at 0). These
// selections, as sets, are the design's groups: a G line lists them, each in tree order, separated
// by " | ", in the order of their first index, and the probe checked ("structure: as QtRocket's
// test rebuilds it") that every massive component is in exactly one group and that its selection
// is the component followed by the rest of its group in tree order, which the test rebuilds from
// the groups. No group holds a component that is not massive (the Rocket, a stage, a pod set or a
// booster set), in any design.

#include <array>
#include <string_view>

namespace QtRocket::Gui::Test
{

/// The same-colour groups of a design (see the file comment).
struct SameColorGroupsPin
{
    /// The design's name in OpenDesignsExitGolden.
    std::string_view design;
    /// Its groups: tree indices, separated by spaces, the groups by " | ".
    std::string_view groups;
};

/// The groups of the 66 designs, in the suite's order.
inline constexpr std::array<SameColorGroupsPin, 66> kOpenDesignsSameColorGroups{{
    {.design = "example_3d_printable_nose_cone_and_fins",
     .groups = "2 8 9 10 11 12 13 14 | 3 5 6 7 | 4 | 15"},
    {.design = "example_a_simple_model_rocket", .groups = "2 | 3 | 4 5 6 9 12 | 7 | 8 | 10 | 11"},
    {.design = "example_arc_payload_rocket",
     .groups = "2 14 16 | 3 9 | 4 6 7 10 12 | 5 | 11 13 | 15"},
    {.design = "example_airstart_timing",
     .groups = "2 | 3 5 8 9 10 12 14 | 4 11 | 6 | 7 | 13 | 15 16 17"},
    {.design = "example_chute_release", .groups = "2 | 3 8 13 | 4 5 6 7 12 | 9 | 10 | 11 | 14"},
    {.design = "example_clustered_motors",
     .groups = "2 | 3 | 4 6 | 5 7 8 9 10 14 15 | 11 12 | 13 | 16"},
    {.design = "example_deployable_payload",
     .groups = "2 | 3 | 4 6 7 10 11 12 15 18 | 5 | 9 | 13 | 14 | 16 | 17"},
    {.design = "example_dual_parachute_deployment",
     .groups = "2 | 3 8 12 14 | 4 6 10 13 15 17 18 19 | 5 7 9 11 | 16"},
    {.design = "example_parallel_booster_staging",
     .groups = "2 6 | 3 8 9 10 11 13 14 15 16 | 4 7 | 12 | 17"},
    {.design = "example_pods_airframes_and_winglets",
     .groups = "2 5 9 14 18 19 | 3 6 7 21 23 | 4 | 8 | 11 12 13 17 22 | 16 | 20"},
    {.design = "example_pods_powered_with_recovery_deployment",
     .groups = "2 3 5 6 7 8 13 | 9 11 12 | 10 14"},
    {.design = "example_simulation_extensions",
     .groups = "2 | 3 5 6 7 9 12 13 15 19 20 | 4 | 8 | 10 14 17 | 11 | 16 | 18 | 21 22 23"},
    {.design = "example_simulation_scripting",
     .groups = "2 | 3 5 6 7 9 12 13 15 19 20 | 4 | 8 | 10 14 17 | 11 | 16 | 18 | 21 22 23"},
    {.design = "example_three_stage_low_power_rocket",
     .groups = "2 | 3 14 21 | 4 5 6 8 9 17 24 | 7 15 16 22 23 | 10 18 25 | 11 19 26 | 12 27"},
    {.design = "example_tube_fin_rocket", .groups = "2 | 3 | 4 5 6 | 7 | 8"},
    {.design = "example_two_stage_high_power_rocket",
     .groups = "2 8 22 29 49 | 3 6 16 18 41 43 | 4 9 12 19 23 26 31 32 33 35 37 44 47 | 5 7 10 11 "
               "13 14 17 20 21 24 25 27 30 34 36 38 39 42 45 46 48 | 15 40"},
    {.design = "resave_example_3d_printable_nose_cone_and_fins",
     .groups = "2 8 9 10 11 12 13 14 | 3 5 6 7 | 4 | 15"},
    {.design = "resave_example_a_simple_model_rocket",
     .groups = "2 | 3 | 4 5 6 9 12 | 7 | 8 | 10 | 11"},
    {.design = "resave_example_arc_payload_rocket",
     .groups = "2 14 16 | 3 9 | 4 6 7 10 12 | 5 | 11 13 | 15"},
    {.design = "resave_example_airstart_timing",
     .groups = "2 | 3 5 8 9 10 12 14 | 4 11 | 6 | 7 | 13 | 15 16 17"},
    {.design = "resave_example_chute_release",
     .groups = "2 | 3 8 13 | 4 5 6 7 12 | 9 | 10 | 11 | 14"},
    {.design = "resave_example_clustered_motors",
     .groups = "2 | 3 | 4 6 | 5 7 8 9 10 14 15 | 11 12 | 13 | 16"},
    {.design = "resave_example_deployable_payload",
     .groups = "2 | 3 | 4 6 7 10 11 12 15 18 | 5 | 9 | 13 | 14 | 16 | 17"},
    {.design = "resave_example_dual_parachute_deployment",
     .groups = "2 | 3 8 12 14 | 4 6 10 13 15 17 18 19 | 5 7 9 11 | 16"},
    {.design = "resave_example_parallel_booster_staging",
     .groups = "2 6 | 3 8 9 10 11 13 14 15 16 | 4 7 | 12 | 17"},
    {.design = "resave_example_pods_airframes_and_winglets",
     .groups = "2 5 9 14 18 19 | 3 6 7 21 23 | 4 | 8 | 11 12 13 17 22 | 16 | 20"},
    {.design = "resave_example_pods_powered_with_recovery_deployment",
     .groups = "2 3 5 6 7 8 13 | 9 11 12 | 10 14"},
    {.design = "resave_example_simulation_extensions",
     .groups = "2 | 3 5 6 7 9 12 13 15 19 20 | 4 | 8 | 10 14 17 | 11 | 16 | 18 | 21 22 23"},
    {.design = "resave_example_simulation_scripting",
     .groups = "2 | 3 5 6 7 9 12 13 15 19 20 | 4 | 8 | 10 14 17 | 11 | 16 | 18 | 21 22 23"},
    {.design = "resave_example_three_stage_low_power_rocket",
     .groups = "2 | 3 14 21 | 4 5 6 8 9 17 24 | 7 15 16 22 23 | 10 18 25 | 11 19 26 | 12 27"},
    {.design = "resave_example_tube_fin_rocket", .groups = "2 | 3 | 4 5 6 | 7 | 8"},
    {.design = "resave_example_two_stage_high_power_rocket",
     .groups = "2 8 22 29 49 | 3 6 16 18 41 43 | 4 9 12 19 23 26 31 32 33 35 37 44 47 | 5 7 10 11 "
               "13 14 17 20 21 24 25 27 30 34 36 38 39 42 45 46 48 | 15 40"},
    {.design = "testrocket_estes_alpha_iii", .groups = "2 | 3 | 4 7 8 9 | 5 | 6"},
    {.design = "testrocket_beta", .groups = "2 16 | 3 11 | 4 7 8 9 13 | 5 15 | 6 12 14"},
    {.design = "testrocket_simple_2_stage", .groups = "2 4"},
    {.design = "testrocket_big_blue", .groups = "2 | 3 | 4 5"},
    {.design = "testrocket_iso_haisu",
     .groups = "2 | 3 10 15 | 4 | 5 11 16 | 6 7 8 9 12 13 14 17 18 19 20"},
    {.design = "testrocket_falcon_9_heavy", .groups = "2 4 12 | 3 5 8 10 13 | 6 7 15 | 14"},
    {.design = "testrocket_multi_stage_event_test_rocket", .groups = "2 9 | 3 6 10 | 4 7 11"},
    {.design = "testrocket_end_plate_rocket", .groups = "2 | 3 6 | 4 7"},
    {.design = "testrocket_estes_alpha_iii_with_pods", .groups = "2 | 3 10 | 4 | 5 | 6 7 8 11"},
    {.design = "testrocket_estes_alpha_iii_with_motor_pods",
     .groups = "2 | 3 11 | 4 7 8 9 | 5 | 6 12"},
    {.design = "testrocket_estes_alpha_iii_with_second_motor",
     .groups = "2 | 3 | 4 7 8 9 | 5 | 6 10"},
    {.design = "testrocket_estes_alpha_iii_with_inline_pod",
     .groups = "2 | 3 5 6 | 7 10 11 12 | 8 | 9"},
    {.design = "testrocket_cluster_pods", .groups = "2 5 | 3 6"},
    {.design = "legacy_simplerocket", .groups = "2 | 3 | 4 5 7 8 9 10 11 12 | 6 | 13"},
    {.design = "legacy_v1_0_roll_stabilized", .groups = "2 | 3 | 4 | 5 6 7 8 9 10 13 | 11 12"},
    {.design = "legacy_v1_4_roll_stabilized", .groups = "2 | 3 | 4 | 5 6 7 8 9 10 13 | 11 12"},
    {.design = "legacy_v1_5_preset_usage", .groups = "2 | 3 | 4 5 8 9 | 6 | 7"},
    {.design = "legacy_v1_6_a_simple_model_rocket",
     .groups = "2 | 3 | 4 | 5 | 6 8 9 10 11 | 7 | 12"},
    {.design = "legacy_v1_6_apocd",
     .groups =
         "2 3 6 8 11 13 14 15 16 17 18 19 20 21 22 23 24 28 29 30 | 4 7 9 12 | 5 10 25 26 27"},
    {.design = "legacy_v1_6_boosted_dart",
     .groups = "2 4 5 8 10 11 22 | 3 7 9 | 6 21 23 | 13 14 15 | 16 17 18 | 19 | 20 | 24 25"},
    {.design = "legacy_v1_6_high_power_airstart",
     .groups = "2 | 3 5 8 9 10 16 17 | 4 11 | 6 | 7 | 12 | 13 14 15"},
    {.design = "legacy_v1_6_preset_usage_decals_first", .groups = "2 4 6 9 | 3 | 5 8 | 7"},
    {.design = "legacy_v1_6_simulation_listeners",
     .groups = "2 | 3 5 6 7 9 12 13 15 19 20 | 4 | 8 | 10 14 17 | 11 | 16 | 18 | 21 22 23"},
    {.design = "legacy_v1_6_tarc_payloader",
     .groups = "2 14 16 | 3 9 | 4 | 5 6 7 10 12 | 11 13 | 15"},
    {.design = "legacy_v1_6_three_stage_rocket",
     .groups = "2 | 3 14 21 | 4 19 26 | 5 15 16 22 23 | 6 8 9 10 11 18 25 | 7 17 24 | 12 27"},
    {.design = "legacy_v1_7_simulation_extensions_and_scripting",
     .groups = "2 | 3 5 6 7 9 12 13 15 19 20 | 4 | 8 | 10 14 17 | 11 | 16 | 18 | 21 22 23"},
    {.design = "legacy_v1_7_tube_fin", .groups = "2 | 3 | 4 | 5"},
    {.design = "legacy_v1_8_logo_rocket", .groups = "2 5 8 | 3 6 7"},
    {.design = "legacy_v1_8_parallel_staging_example",
     .groups = "2 4 13 | 3 5 9 14 | 6 7 10 11 15"},
    {.design = "legacy_v1_8_pods_example", .groups = "2 5 12 | 3 6 10 13 | 4 7 8 14 15 16"},
    {.design = "legacy_v1_9_chute_release", .groups = "2 | 3 8 13 | 4 5 6 7 12 | 9 | 10 | 11 | 14"},
    {.design = "coverage_kitchen_sink", .groups = "2 | 3 | 4 7 8 9 | 5 | 6"},
    {.design = "coverage_stored_flight", .groups = "2 | 3 | 4 7 8 9 | 5 | 6"},
    {.design = "gui_from_scratch", .groups = "2 | 3 | 4 6 7 8 9 12 13 | 5 | 10 | 11"},
}};

}  // namespace QtRocket::Gui::Test

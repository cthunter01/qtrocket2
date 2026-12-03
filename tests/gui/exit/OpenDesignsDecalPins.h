#pragma once

// OpenRocket's File > Save decal images... (ExportDecalAction, with its ExportDecalSelectionDialog
// and SaveFileChooser.configureForTargets()) for the sixteen example designs (data/examples) of the
// exit suite OpenDesignsExitGolden (OpenDesigns.h), pinned by hand for its test
// OpenDesignsExitGoldenDecals (open_designs_exit_tests.cpp, plan 12.6's E2, the M5 critic's C10)
// from the transcript of tools/openrocket-probes/decal-export (DecalExportProbe, OpenRocket
// 5f164fd0e, under xvfb):
// - kOpenDesignsDecalImages, its D lines: the decal images of each example that has some (12 of
//   the 16: "Dual parachute deployment", "Pods--airframes and winglets", "Pods--powered with
//   recovery deployment" and "Two stage high power rocket" have none, and their menu item is
//   disabled), in the order of the design's decal list: the name, the file name the dialog lists
//   and the export writes, the bytes' count and SHA-256 (each equal to the example's archive
//   entry of that name), and the image as ImageIO reads it (its format, the name Qt gives it too,
//   and its size);
// - kOpenDesignsDecalDialogs, its "selected row" lines: the size of the selection dialog's preview
//   of its first row (the first row is selected, every row is ticked and reads the file name, and
//   the dialog would export every decal in the list's order: the ROW and "selected decals" lines).
// The export (the CHOOSER, EXPORT and F lines) asks for a file with the decal's file name proposed
// in the default directory for one decal (SaveFileChooser's SINGLE_FILE mode) and for a directory
// for several (DIRECTORY), and writes each decal under its file name with the decal's bytes: no
// overwrite question in an empty directory.

#include <array>
#include <cstddef>
#include <string_view>

namespace QtRocket::Gui::Test
{

/// A decal image of an example (see the file comment).
struct DecalImagePin
{
    /// The example's name in OpenDesignsExitGolden.
    std::string_view design;
    /// The decal's name (DecalImage.getName()) and its file name (new File(name).getName()).
    std::string_view name;
    std::string_view fileName;
    /// Its bytes: their count and SHA-256 (lower case hexadecimal).
    std::size_t      bytes{};
    std::string_view sha256;
    /// The image: its format ("png", "jpeg", "gif") and size.
    std::string_view format;
    int              width{};
    int              height{};
};

/// The decal images of the examples, in the suite's order of the examples and each example's
/// decal list's order.
inline constexpr std::array<DecalImagePin, 23> kOpenDesignsDecalImages{{
    {.design   = "example_3d_printable_nose_cone_and_fins",
     .name     = "decals/dont-print-sticker.png",
     .fileName = "dont-print-sticker.png",
     .bytes    = 64698,
     .sha256   = "8aaf639057328298012b405fcf276155d55d6f9bb38190048c3249bf362e4be3",
     .format   = "png",
     .width    = 780,
     .height   = 1520},
    {.design   = "example_a_simple_model_rocket",
     .name     = "decals/BodyStripe.png",
     .fileName = "BodyStripe.png",
     .bytes    = 257,
     .sha256   = "b755502e959e675ce40e4c9ae4e9edb3b49e26cc9c3b67c73c3f9ea69e3d8454",
     .format   = "png",
     .width    = 64,
     .height   = 64},
    {.design   = "example_a_simple_model_rocket",
     .name     = "decals/TailStripe.png",
     .fileName = "TailStripe.png",
     .bytes    = 267,
     .sha256   = "10214b018ce1847af91ebf0da073f9f5659586daf905bd1a68a7c5e59418b5eb",
     .format   = "png",
     .width    = 64,
     .height   = 64},
    {.design   = "example_arc_payload_rocket",
     .name     = "decals/spiral-wound-alpha.png",
     .fileName = "spiral-wound-alpha.png",
     .bytes    = 2044,
     .sha256   = "47764d585bbb3f04bcf28d372dd9d8a1f8a64641bf206afe7a72b9bb7b5fa0e2",
     .format   = "png",
     .width    = 200,
     .height   = 200},
    {.design   = "example_airstart_timing",
     .name     = "decals/patriot.png",
     .fileName = "patriot.png",
     .bytes    = 2121,
     .sha256   = "7248e5296514d95bd7097b596b0849cce9f0982394fff169881a841289702e60",
     .format   = "png",
     .width    = 256,
     .height   = 256},
    {.design   = "example_chute_release",
     .name     = "decals/BodyStripe.png",
     .fileName = "BodyStripe.png",
     .bytes    = 257,
     .sha256   = "b755502e959e675ce40e4c9ae4e9edb3b49e26cc9c3b67c73c3f9ea69e3d8454",
     .format   = "png",
     .width    = 64,
     .height   = 64},
    {.design   = "example_chute_release",
     .name     = "decals/TailStripe.png",
     .fileName = "TailStripe.png",
     .bytes    = 267,
     .sha256   = "10214b018ce1847af91ebf0da073f9f5659586daf905bd1a68a7c5e59418b5eb",
     .format   = "png",
     .width    = 64,
     .height   = 64},
    {.design   = "example_clustered_motors",
     .name     = "decals/grad.png",
     .fileName = "grad.png",
     .bytes    = 317,
     .sha256   = "2b8ef7c980d1673491bb141d81ace60596f116acb09439e814c39f9d5bd0badc",
     .format   = "png",
     .width    = 32,
     .height   = 32},
    {.design   = "example_deployable_payload",
     .name     = "decals/BodyStripe.png",
     .fileName = "BodyStripe.png",
     .bytes    = 257,
     .sha256   = "b755502e959e675ce40e4c9ae4e9edb3b49e26cc9c3b67c73c3f9ea69e3d8454",
     .format   = "png",
     .width    = 64,
     .height   = 64},
    {.design   = "example_deployable_payload",
     .name     = "decals/TailStripe.png",
     .fileName = "TailStripe.png",
     .bytes    = 267,
     .sha256   = "10214b018ce1847af91ebf0da073f9f5659586daf905bd1a68a7c5e59418b5eb",
     .format   = "png",
     .width    = 64,
     .height   = 64},
    {.design   = "example_parallel_booster_staging",
     .name     = "/datafiles/textures/balsa.jpg",
     .fileName = "balsa.jpg",
     .bytes    = 54032,
     .sha256   = "22fcd02a0dd8cf8703f12f520f76ba2c73d615f3ac14a4066fa7a83390e2f90d",
     .format   = "jpeg",
     .width    = 512,
     .height   = 512},
    {.design   = "example_parallel_booster_staging",
     .name     = "/datafiles/textures/chute.jpg",
     .fileName = "chute.jpg",
     .bytes    = 6686,
     .sha256   = "679e09ea0782660692eecad70770feadd00a0db68003c22b63c6caddb1d9db1b",
     .format   = "jpeg",
     .width    = 128,
     .height   = 128},
    {.design   = "example_parallel_booster_staging",
     .name     = "/datafiles/textures/hardboard.jpg",
     .fileName = "hardboard.jpg",
     .bytes    = 12599,
     .sha256   = "a1222fc268d8b257fb34fa65caee0e7fd734a68e1a808c91a985a525c94cb33f",
     .format   = "jpeg",
     .width    = 256,
     .height   = 256},
    {.design   = "example_parallel_booster_staging",
     .name     = "/datafiles/textures/spiral-wound-alpha.png",
     .fileName = "spiral-wound-alpha.png",
     .bytes    = 2044,
     .sha256   = "47764d585bbb3f04bcf28d372dd9d8a1f8a64641bf206afe7a72b9bb7b5fa0e2",
     .format   = "png",
     .width    = 200,
     .height   = 200},
    {.design   = "example_parallel_booster_staging",
     .name     = "/datafiles/textures/wadding.png",
     .fileName = "wadding.png",
     .bytes    = 12495,
     .sha256   = "60ea9baabe53113465c019a90ac98c1dc59942167bf8fb916359c98cf132a7de",
     .format   = "png",
     .width    = 128,
     .height   = 128},
    {.design   = "example_parallel_booster_staging",
     .name     = "/datafiles/textures/wood.jpg",
     .fileName = "wood.jpg",
     .bytes    = 43305,
     .sha256   = "4c5fe863a4ce7a7d6b93604ac89bbfc6146cc47dc01c805d57d09fa7288f08d4",
     .format   = "jpeg",
     .width    = 512,
     .height   = 512},
    {.design   = "example_simulation_extensions",
     .name     = "decals/skunk.jpg",
     .fileName = "skunk.jpg",
     .bytes    = 15601,
     .sha256   = "8c674434aa78b423d2badfbbc8a99ea20c050320a04e62ed5062b79bbfe42b70",
     .format   = "jpeg",
     .width    = 128,
     .height   = 450},
    {.design   = "example_simulation_extensions",
     .name     = "decals/sticker.gif",
     .fileName = "sticker.gif",
     .bytes    = 1109,
     .sha256   = "548c45a82299dfdbb10a1d02bf319d25138b5d8187be752eb27bb3291b521e7f",
     .format   = "gif",
     .width    = 32,
     .height   = 32},
    {.design   = "example_simulation_scripting",
     .name     = "decals/skunk.jpg",
     .fileName = "skunk.jpg",
     .bytes    = 15601,
     .sha256   = "8c674434aa78b423d2badfbbc8a99ea20c050320a04e62ed5062b79bbfe42b70",
     .format   = "jpeg",
     .width    = 128,
     .height   = 450},
    {.design   = "example_simulation_scripting",
     .name     = "decals/sticker.gif",
     .fileName = "sticker.gif",
     .bytes    = 1109,
     .sha256   = "548c45a82299dfdbb10a1d02bf319d25138b5d8187be752eb27bb3291b521e7f",
     .format   = "gif",
     .width    = 32,
     .height   = 32},
    {.design   = "example_three_stage_low_power_rocket",
     .name     = "decals/gStripe.png",
     .fileName = "gStripe.png",
     .bytes    = 225,
     .sha256   = "c2f546e8f82474cb2c619b54d24177206177b4962ada8b61d6f1ca1e1730d903",
     .format   = "png",
     .width    = 32,
     .height   = 32},
    {.design   = "example_tube_fin_rocket",
     .name     = "decals/Background.00.01.png",
     .fileName = "Background.00.01.png",
     .bytes    = 650,
     .sha256   = "811479309b92f3a7e2a16eb32f4a4225ef8e36299025512bb632a1e0af80cd7a",
     .format   = "png",
     .width    = 100,
     .height   = 1000},
    {.design   = "example_tube_fin_rocket",
     .name     = "decals/Background.00.02.png",
     .fileName = "Background.00.02.png",
     .bytes    = 881,
     .sha256   = "bd47d28ae7984060c36852592d077927f7aa8840757ce7a524dd90dc1a6f6f33",
     .format   = "png",
     .width    = 100,
     .height   = 329},
}};

/// The selection dialog of an example with decal images: the size of its preview of the first row.
struct DecalDialogPin
{
    std::string_view design;
    int              previewWidth{};
    int              previewHeight{};
};

/// The selection dialogs of the twelve examples with decal images, in the suite's order.
inline constexpr std::array<DecalDialogPin, 12> kOpenDesignsDecalDialogs{{
    {.design        = "example_3d_printable_nose_cone_and_fins",
     .previewWidth  = 103,
     .previewHeight = 200},
    {.design = "example_a_simple_model_rocket", .previewWidth = 64, .previewHeight = 64},
    {.design = "example_arc_payload_rocket", .previewWidth = 200, .previewHeight = 200},
    {.design = "example_airstart_timing", .previewWidth = 200, .previewHeight = 200},
    {.design = "example_chute_release", .previewWidth = 64, .previewHeight = 64},
    {.design = "example_clustered_motors", .previewWidth = 32, .previewHeight = 32},
    {.design = "example_deployable_payload", .previewWidth = 64, .previewHeight = 64},
    {.design = "example_parallel_booster_staging", .previewWidth = 200, .previewHeight = 200},
    {.design = "example_simulation_extensions", .previewWidth = 57, .previewHeight = 200},
    {.design = "example_simulation_scripting", .previewWidth = 57, .previewHeight = 200},
    {.design = "example_three_stage_low_power_rocket", .previewWidth = 32, .previewHeight = 32},
    {.design = "example_tube_fin_rocket", .previewWidth = 20, .previewHeight = 200},
}};

}  // namespace QtRocket::Gui::Test

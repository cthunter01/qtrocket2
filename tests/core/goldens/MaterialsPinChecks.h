#pragma once

// Comparisons of QtRocket's materials with the materials pins' states (MaterialsPins.h): the
// application's user materials, a design's document materials and its components' materials, each
// as lines of their fields and flags, and the design the scenarios start from. The tests of the
// material combo box's binding and buttons (Milestone 5, run 2, parts M1 and M2) and of the
// Materials page (part M3) compare these lines with the pins' (equal vectors: no mismatch).
// Test-only, Qt-free: QtRocket_test_support.

#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/material/MaterialGroup.h"
#include "QtRocket/material/MaterialStorage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/Parachute.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "goldens/MaterialsPins.h"

namespace QtRocket::Test
{

/// @p material as one line of its fields and flags: Material::toStorableString(), then
/// " user-defined" or " built-in", and with @p withDocument " document" or " application"
/// ("BULK|Combo bulk|900.0|1.2E9|Plastics user-defined document"; Material's equality ignores the
/// flags).
[[nodiscard]] std::string materialStateLine(const Material& material, bool withDocument);

/// The pins' @p pin as materialStateLine() writes its material, with the document flag when the
/// pin has one (a database's material) and without it otherwise (a component's).
[[nodiscard]] std::string materialPinLine(const MaterialPin& pin);

/// materialPinLine() of each of @p pins, in order.
[[nodiscard]] std::vector<std::string> materialPinLines(const std::vector<MaterialPin>& pins);

/// The group whose display name is @p name ("Plastics", "Paper Products"); a test failure and
/// CUSTOM for none.
[[nodiscard]] MaterialGroup materialGroupNamed(std::string_view name);

/// The material of @p component's slot @p slot, as the pins name the slots: "Material" (the
/// component's own), "LineMaterial" (a parachute's shroud lines) or "FilletMaterial" (a fin set's
/// fillets).
/// @throws BugError when the component has no such slot
[[nodiscard]] Material slotMaterial(const RocketComponent& component, std::string_view slot);

/// The materials of @p application that are user-defined or document materials, the bulk, then
/// the surface, then the line database, each in its order, as materialStateLine() with the
/// document flag (the pins' MaterialsStatePin::application).
[[nodiscard]] std::vector<std::string> applicationMaterialLines(const MaterialStorage& application);

/// The document materials of @p document, in the order a saver writes them, as
/// materialStateLine() with the document flag (the pins'
/// MaterialDesignStatePin::documentMaterials).
[[nodiscard]] std::vector<std::string> documentMaterialLines(const OpenRocketDocument& document);

/// For each of @p pins and the component at the same index of @p components, "<the component's
/// name> <slot>: <its material>" for every slot the pin has, in the pin's order, the material as
/// materialStateLine() with the document flag when the pin's has one (the pins'
/// MaterialComponentPin; compare with pinnedComponentMaterialLines()).
[[nodiscard]] std::vector<std::string> componentMaterialLines(
    std::span<const RocketComponent* const>  components,
    const std::vector<MaterialComponentPin>& pins);

/// The lines of the pins' own @p pins, as componentMaterialLines() writes them.
[[nodiscard]] std::vector<std::string> pinnedComponentMaterialLines(
    const std::vector<MaterialComponentPin>& pins);

/// A design "A" of the scenarios as the probe makes it (MaterialsProbe.newDesign()): a new rocket
/// whose stage holds the nose cone "Nose" and the body tube "Tube", with the default parachute
/// in the tube when asked for (the scenario combo-add-custom-material), saved
/// (OpenRocketDocument::setSaved()). The components keep their constructors' materials, which
/// are the pins' "before".
struct MaterialsScenarioDesign
{
    std::unique_ptr<OpenRocketDocument> document;
    NoseCone*                           nose{nullptr};
    BodyTube*                           tube{nullptr};
    /// Null without a parachute.
    Parachute* chute{nullptr};

    explicit MaterialsScenarioDesign(bool withParachute);

    /// The components the pins list, in their order: the nose cone, the tube and the parachute.
    [[nodiscard]] std::vector<const RocketComponent*> components() const;
};

}  // namespace QtRocket::Test

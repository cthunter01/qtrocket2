#pragma once

#include "QtRocket/unit/GeneralUnit.h"

namespace QtRocket
{
class UnitGroup;
}  // namespace QtRocket

namespace QtRocket::Gui
{

/// The unit of the Appearance tab's texture scale and offset fields (OpenRocket's private
/// AppearancePanel.TEXTURE_UNIT, swing gui/configdialog/AppearancePanel.java:126-145: "a non-unit
/// that adjusts by a small amount, suitable for values that are on the 0-1 scale"): a GeneralUnit
/// of multiplier 1 without a symbol and of two significant digits (GeneralUnit(1, "", 2): rounding
/// to tenths below 10, two significant digits above), whose spinner steps by 0.1 (getNextValue()
/// adds 0.1, getPreviousValue() subtracts it, unrounded). What it prints, rounds and steps to is
/// pinned from tools/openrocket-probes/decal-model ("== texture unit").
///
/// group() is the unit group of this one unit, which the fields' DoubleBindings are made with
/// (Java: new DoubleModel(builder, "ScaleX", TEXTURE_UNIT)): a process-wide group that never
/// changes (its one unit is its default for good), as Java's static field.
class TextureUnit final : public GeneralUnit
{
public:
    TextureUnit();
    ~TextureUnit() override = default;

    // A unit is kept by its group; GeneralUnit's copies are for subclasses only.
    TextureUnit(const TextureUnit&)            = delete;
    TextureUnit& operator=(const TextureUnit&) = delete;
    TextureUnit(TextureUnit&&)                 = delete;
    TextureUnit& operator=(TextureUnit&&)      = delete;

    /// @p value + 0.1.
    [[nodiscard]] double getNextValue(double value) const override;
    /// @p value - 0.1.
    [[nodiscard]] double getPreviousValue(double value) const override;

    /// The group of the texture unit (Java's TEXTURE_UNIT), alive for the whole process.
    [[nodiscard]] static const UnitGroup& group();
};

}  // namespace QtRocket::Gui

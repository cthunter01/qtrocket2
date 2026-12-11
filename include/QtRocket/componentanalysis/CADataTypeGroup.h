#pragma once

#include <array>
#include <string_view>

namespace QtRocket
{

/// The groups the component analysis' data types are sorted into (OpenRocket's
/// componentanalysis/CADataTypeGroup instances), in priority order: the domain parameters a sweep
/// runs over, then the stability, drag and roll values of its tables and plots. Java compares and
/// equates groups by priority alone; the priorities are distinct, so the enum's own comparison
/// operators give the same order and equality, and compareTo() gives Java's exact result.
///
/// Java's getName() is the translated name; displayName() is the English one and displayKey() its
/// translation key, which the GUI translates (as FlightDataTypeGroup's).
enum class CADataTypeGroup
{
    DOMAIN_PARAMETER,  ///< priority 0: the domain types (CADomainDataType)
    STABILITY,         ///< priority 10
    DRAG,              ///< priority 20
    ROLL,              ///< priority 30
};

/// The four groups in priority order.
inline constexpr std::array<CADataTypeGroup, 4> kAllCADataTypeGroups{
    CADataTypeGroup::DOMAIN_PARAMETER,
    CADataTypeGroup::STABILITY,
    CADataTypeGroup::DRAG,
    CADataTypeGroup::ROLL,
};

/// The translation key of the group's name, e.g. "CADataTypeGroup.DRAG".
[[nodiscard]] std::string_view displayKey(CADataTypeGroup group) noexcept;

/// The English name (CADataTypeGroup.getName() and toString() with OpenRocket's English
/// messages), e.g. "Drag Characteristics".
[[nodiscard]] std::string_view displayName(CADataTypeGroup group) noexcept;

/// The sort priority (getPriority()): lower sorts first.
[[nodiscard]] int priority(CADataTypeGroup group) noexcept;

/// CADataTypeGroup.compareTo: the difference of the priorities, negative when @p a sorts before
/// @p b.
[[nodiscard]] int compareTo(CADataTypeGroup a, CADataTypeGroup b) noexcept;

}  // namespace QtRocket

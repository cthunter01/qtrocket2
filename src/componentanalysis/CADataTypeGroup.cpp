#include "QtRocket/componentanalysis/CADataTypeGroup.h"

#include <string_view>

namespace QtRocket
{

namespace
{

struct GroupInfo
{
    std::string_view displayKey;
    std::string_view displayName;
    int              priority;
};

/// CADataTypeGroup's constructor arguments per group, with the English message texts.
[[nodiscard]] const GroupInfo& info(CADataTypeGroup group) noexcept
{
    static constexpr GroupInfo kDomainParameter{
        .displayKey = "CADataTypeGroup.DOMAIN", .displayName = "Domain Parameter", .priority = 0};
    static constexpr GroupInfo kStability{
        .displayKey = "CADataTypeGroup.STABILITY", .displayName = "Stability", .priority = 10};
    static constexpr GroupInfo kDrag{.displayKey  = "CADataTypeGroup.DRAG",
                                     .displayName = "Drag Characteristics",
                                     .priority    = 20};
    static constexpr GroupInfo kRoll{
        .displayKey = "CADataTypeGroup.ROLL", .displayName = "Roll Dynamics", .priority = 30};

    switch (group)
    {
        case CADataTypeGroup::DOMAIN_PARAMETER:
            return kDomainParameter;
        case CADataTypeGroup::STABILITY:
            return kStability;
        case CADataTypeGroup::DRAG:
            return kDrag;
        case CADataTypeGroup::ROLL:
            return kRoll;
    }
    return kDomainParameter;  // no enumerator (a cast value): the first group
}

}  // namespace

std::string_view displayKey(CADataTypeGroup group) noexcept
{
    return info(group).displayKey;
}

std::string_view displayName(CADataTypeGroup group) noexcept
{
    return info(group).displayName;
}

int priority(CADataTypeGroup group) noexcept
{
    return info(group).priority;
}

int compareTo(CADataTypeGroup a, CADataTypeGroup b) noexcept
{
    return priority(a) - priority(b);
}

}  // namespace QtRocket

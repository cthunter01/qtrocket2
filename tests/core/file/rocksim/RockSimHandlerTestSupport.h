#pragma once

#include <concepts>
#include <memory>
#include <string_view>
#include <utility>

#include "QtRocket/file/DocumentLoadingContext.h"
#include "QtRocket/file/rocksim/BaseHandler.h"
#include "QtRocket/file/rocksim/PositionDependentHandler.h"
#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/file/simplesax/PlainTextHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Error.h"

// What the tests of the RockSim import's handler framework share: a component handler of the
// tests' own on BaseHandler or PositionDependentHandler, which makes a component of any class
// as the import's handlers make theirs (the component handlers of the import are the tests'
// subjects of their own). The XML a test runs through a handler goes through runHandler() and
// HandlerFixture of file/openrocket/HandlerTestSupport.h.

namespace QtRocket::Test
{

/// A handler of the RockSim import that makes a component of the class @p C on @p Base
/// (BaseHandler or PositionDependentHandler), at the depth of a part of a stage, the way the
/// import's handlers make theirs: newComponent(), then attached to the parent it is given with
/// Java's check and the loader's bounds (or kept, without a parent); an <AttachedParts> is read
/// by an AttachedPartsHandler of the component, every other element is plain text. Its
/// material type is the one it is given. The protected helpers of the base are public here.
template <std::derived_from<RocketComponent> C, std::derived_from<BaseHandler> Base = BaseHandler>
class TestPartHandler final : public Base
{
public:
    /// The depth of a part of a stage, which the handler's component has.
    static constexpr int kDepth = 2;

    /// A handler whose component is attached to @p parent when it may be (or kept when not),
    /// with the warning of a refusal in @p warnings.
    TestPartHandler(const DocumentLoadingContext& context, RocketComponent& parent,
                    WarningSet& warnings, Material::Type type = Material::Type::BULK)
      : Base(context, kDepth), m_type(type)
    {
        std::unique_ptr<C> component = this->template newComponent<C>();
        m_component                  = component.get();
        m_attached                   = this->attachOrKeep(parent, std::move(component), warnings);
    }

    /// A handler whose component is in no tree (kept by the handler).
    explicit TestPartHandler(const DocumentLoadingContext& context,
                             Material::Type                type = Material::Type::BULK)
      : Base(context, kDepth),
        m_component(&this->keep(this->template newComponent<C>())),
        m_type(type)
    {
    }

    [[nodiscard]] Result<ElementHandler*> openElement(std::string_view element,
                                                      const ElementHandler::Attributes& /*a*/,
                                                      WarningSet& /*warnings*/) override
    {
        if (element == RockSimCommonConstants::kAttachedParts)
        {
            return this->attachedPartsHandler(*m_component);
        }
        return &PlainTextHandler::instance();
    }

    [[nodiscard]] C& getComponent() override { return *m_component; }

    [[nodiscard]] Material::Type getMaterialType() const override { return m_type; }

    /// Whether the constructor attached the component to its parent.
    [[nodiscard]] bool isAttached() const noexcept { return m_attached; }

    using Base::attachOrKeep;
    using Base::getContext;
    using Base::getDensityType;
    using Base::keep;
    using Base::keepChildHandler;
    using Base::newComponent;
    using Base::releaseKept;
    using Base::setCG;
    using Base::setMaterialName;

private:
    C*             m_component{nullptr};
    Material::Type m_type;
    bool           m_attached{false};
};

}  // namespace QtRocket::Test

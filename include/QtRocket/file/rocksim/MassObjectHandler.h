#pragma once

#include <string_view>

#include "QtRocket/file/rocksim/PositionDependentHandler.h"
#include "QtRocket/file/rocksim/StageHandler.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/rocket/MassComponent.h"
#include "QtRocket/rocket/MassObject.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

class DocumentLoadingContext;
class RocketComponent;

/// Reads a <MassObject> element of RockSim (OpenRocket's file/rocksim/importt/MassObjectHandler):
/// a mass component, or a shock cord, which RockSim has no element of its own for.
///
/// The handler reads the element into a mass component that is in no tree (kept by the handler)
/// and decides at the end. closeElement() reads, after PositionDependentHandler's elements
/// (<Xb>, <LocationMode>; BaseHandler's <KnownMass>, <KnownCG> and <UseKnownCG> override the
/// mass and CG), in RockSim's units (MassObjectHandler.java:439-472):
/// - <Len>, millimetres: the length (which the mass component keeps no less than 0);
/// - <KnownMass>, grams: the mass of the component too;
/// - <KnownCG>: the CG that <UseKnownCG> overrides with becomes 0, whatever the number, as RockSim
///   gives it relative to the front of the parent, which the position already is: the mass
///   object is a point at its position;
/// - <TypeCode>: 1 for a shock cord, 0 for a general mass object;
/// - <Material>: the name of the material, which BaseHandler::endHandler() gives a shock cord
///   (a mass component has none).
/// A number that cannot be read gives BaseHandler::couldNotConvert()'s warning. Every element is
/// plain text.
///
/// endHandler() (MassObjectHandler.java:474-543): the mass object is a shock cord when its
/// <TypeCode> is 1, or when it is at least twice as long as its parent and its <DensityType> is
/// a line density (RockSim's databases do not always say), and the parent takes a shock cord
/// (asked without a warning). Then a new shock cord is attached to the parent (with the warning
/// and the loader's bounds of BaseHandler::attach()), gets PositionDependentHandler's end (its
/// material, of a line density, and its place) and takes the mass component's name, mass and CG
/// overrides, radial direction, radial position and radius; its cord length is the mass
/// component's length and its packed length a hundredth of it (kMassLenFudgeFactor: RockSim
/// gives one length for both), and its radius the parent's inner radius when the parent is a
/// Coaxial. Otherwise the mass component is attached to the parent (with the warning and the
/// bounds), and then gets PositionDependentHandler's end. getComponent() is the shock cord once
/// there is one, the mass component before and otherwise.
///
/// Deviations from OpenRocket:
/// - Every number is read by BaseHandler::parseDouble(), which refuses a NaN and an infinity as a
///   text that is no number (decision L3 of the .ork loader). OpenRocket stores them.
/// - The depth (BaseHandler::getDepth()) and the loader's bounds of BaseHandler; Java's
///   IllegalArgumentException for a null parent cannot happen (it is a reference).
/// - A second endHandler() of a general mass object does not attach the mass component again,
///   which is in the tree already (Java's addChild() would refuse it with an
///   IllegalArgumentException); a load calls it once.
class MassObjectHandler final : public PositionDependentHandler
{
public:
    /// The Rocksim Mass length fudge factor. Rocksim completely exaggerates the length of a mass
    /// object to the point that it looks ridiculous in OpenRocket. This fudge factor is here
    /// merely to get the typical mass object to render in the OpenRocket UI with it's bounds
    /// mostly inside it's parent. The odd thing about it is that Rocksim does not expose the
    /// length of a mass object in the UI and actually treats mass objects as point objects - not 3
    /// or even 2 dimensional. (Java: MASS_LEN_FUDGE_FACTOR.)
    static constexpr int kMassLenFudgeFactor = 100;

    /// The handler of a <MassObject> of the parent @p c, at the depth @p depth (that of a part of
    /// a stage unless given), of a file loaded with @p context; both must outlive the handler.
    /// Nothing goes to @p warnings here: the component is attached at the end.
    MassObjectHandler(const DocumentLoadingContext& context, RocketComponent& c,
                      WarningSet& warnings, int depth = StageHandler::kPartDepth);

    /// Plain text, for every element.
    [[nodiscard]] Result<ElementHandler*> openElement(std::string_view  element,
                                                      const Attributes& attributes,
                                                      WarningSet&       warnings) override;

    /// Reads the elements of the mass object after PositionDependentHandler's (see the class
    /// comment); fails only as PositionDependentHandler does, for an <Xb> or a <LocationMode>
    /// that is no number.
    [[nodiscard]] Result<void> closeElement(std::string_view element, const Attributes& attributes,
                                            std::string_view content,
                                            WarningSet&      warnings) override;

    /// Makes the mass object a shock cord or a mass component and attaches it (see the class
    /// comment). Never fails.
    [[nodiscard]] Result<void> endHandler(std::string_view element, const Attributes& attributes,
                                          std::string_view content, WarningSet& warnings) override;

    /// The component this handler works on (Java: getComponent(), the field current): the mass
    /// component, or the shock cord once endHandler() made one.
    [[nodiscard]] MassObject& getComponent() override;

    /// Material::Type::LINE: a shock cord's (a mass component takes no material).
    [[nodiscard]] Material::Type getMaterialType() const override;

    /// The mass component the handler reads the element into (Java: the field mass), for the
    /// tests.
    [[nodiscard]] MassComponent& getMassComponent() noexcept { return *m_mass; }

    /// The component this handler works on (Java: the field current), for the tests: the same as
    /// getComponent().
    [[nodiscard]] MassObject& getCurrent() noexcept { return *m_current; }

private:
    /// Reads @p element, whose text is @p content, if it is one of the mass object's; false when
    /// its number cannot be read (Java: the NumberFormatException).
    [[nodiscard]] bool closeMassObjectElement(std::string_view element, std::string_view content);

    /// Whether the mass object is a shock cord (Java: inferAsShockCord(); see the class comment).
    [[nodiscard]] bool inferAsShockCord(int theTypeCode, WarningSet& warnings) const;

    /// Makes the mass object a shock cord (Java: mapMassObjectAsShockCord(); see the class
    /// comment).
    [[nodiscard]] Result<void> mapMassObjectAsShockCord(std::string_view  element,
                                                        const Attributes& attributes,
                                                        std::string_view  content,
                                                        WarningSet&       warnings);

    /// The OpenRocket MassComponent - counterpart to the RS MassObject (kept by the handler until
    /// it is attached).
    MassComponent* m_mass{nullptr};
    /// Reference to answer for getComponent().
    MassObject* m_current{nullptr};
    /// Parent.
    RocketComponent* m_parent;
    /// 0 == General, 1 == Shock Cord
    int m_typeCode{0};
};

}  // namespace QtRocket

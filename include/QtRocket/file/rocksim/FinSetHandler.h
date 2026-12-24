#pragma once

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "QtRocket/file/rocksim/RockSimAppearanceBuilder.h"
#include "QtRocket/file/simplesax/AbstractElementHandler.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/rocket/Finish.h"
#include "QtRocket/rocket/position/AxialMethod.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

class DocumentLoadingContext;
class FinSet;
class RocketComponent;

/// Reads a <FinSet> or <CustomFinSet> element of RockSim (OpenRocket's
/// file/rocksim/importt/FinSetHandler). RockSim gives the shape of the fins in the middle of the
/// element, so every value is kept here until the element ends, and the fin set is made then
/// (asOpenRocket()). Not a BaseHandler: it reads the elements of a part itself.
///
/// closeElement() reads, in RockSim's units (FinSetHandler.java:181-284):
/// - <Name>; <Material>, the name of the material; <FinishCode> (rockSimFinishCodeFromCode());
/// - <Xb>, millimetres, and <LocationMode> (rockSimLocationModeFromCode()), in either order: a
///   distance from the back of the parent (BOTTOM) is negated (OpenRocket's issue 881);
/// - <FinCount>; <RootChord>, <TipChord>, <SemiSpan>, <MidChordLen> (read, not used),
///   <SweepDistance>, <Thickness>, <TabLength>, <TabDepth> and <TabOffset>, millimetres;
/// - <TipShapeCode> (TipShapeCode::convertTipShapeCode()); <RadialAngle>, radians, the base
///   rotation; <ShapeCode>: 0 trapezoidal, 1 elliptical, 2 free form, whose outline is the
///   <PointList> (toCoordinates());
/// - <KnownMass>, grams, <Density> and <KnownCG>, no less than 0, and <UseKnownCG> "1": the
///   override of the mass and CG (BaseHandler::setOverride()); <CalcMass>, grams, and <CalcCG>,
///   millimetres, the mass and CG RockSim computed;
/// - and every element through a RockSimAppearanceBuilder.
/// A number that cannot be read gives BaseHandler::couldNotConvert()'s warning (and the element
/// does nothing else). Not read, as in OpenRocket: <DensityType>, the fin set's <Color> and
/// <CantAngle>. Every element is plain text.
///
/// endHandler() (FinSetHandler.java:286-317) makes the fin set (asOpenRocket()); a trapezoidal
/// one on a transition or a nose cone, which take free form fins only, becomes a free form one
/// (FreeformFinSet::convertFinSet()). It gets the builder's appearance. When the parent takes it:
/// the override of <UseKnownCG>; when there is none and the cross section is an airfoil, the mass
/// and CG RockSim computed as an override all the same (RockSim computes one mass for every cross
/// section, OpenRocket not); the material of <Material>, a bulk one of <Density>; and it is
/// attached. Otherwise "<the fin set's component name> can not be attached to <the parent's
/// component name>, ignoring component." ("Trapezoidal Fin Set can not be attached to Pod Set,
/// ignoring component.": unlike the other parts, the component name of the fin set, not a Java
/// class name), and the fin set is dropped.
///
/// asOpenRocket() (FinSetHandler.java:327-373) makes the fin set of the shape with the default
/// materials the context's preferences name (ComponentHandler::applyDefaultMaterials(), as Java's
/// constructors ask the preferences), a trapezoid of the root chord, tip chord, sweep, semi-span
/// and thickness, an ellipse of the semi-span and root chord, or the outline of the points; then
/// the thickness, the name (the component's default name without one), the fin count (which a
/// fin set keeps within 1 to 8), the axial method and offset (the fin set is in no tree yet: the
/// offset is its position), the base rotation, the cross section, the finish, the tab offset
/// from the front of the fin (AxialMethod::TOP), its length, and its height: the <TabDepth> less
/// how much the parent's front radius exceeds its trailing radius (RockSim measures the tab from
/// the front of the fin).
///
/// Deviations from OpenRocket:
/// - OpenRocket bug 173: a <ShapeCode> other than 0, 1 and 2 makes Java's asOpenRocket() return
///   null and endHandler() die of a NullPointerException, so that the design does not open. Here
///   asOpenRocket() returns null too, and endHandler() ignores the fin set with
///   LoaderWarnings::rockSimUnknownFinShape().
/// - OpenRocket bug 174: without a <LocationMode> Java gives the fin set a null axial method and
///   dies of a NullPointerException. Here the fin set is placed from the front of its parent
///   (AxialMethod::TOP), the default of every other part (PositionDependentHandler) and of an
///   unknown code (rockSimLocationModeFromCode()), not FinSet's own default, BOTTOM.
/// - OpenRocket bug 175: a free form fin set whose <PointList> is missing or gives no point that
///   can be read makes Java's FreeformFinSet.setPoints() die of an IndexOutOfBoundsException.
///   Here the fin set keeps its default outline, with the .ork loader's warning "Illegal fin
///   points specification, ignoring." (FreeformFinSet::setPoints() promises this of its
///   callers).
/// - OpenRocket bug 177: without a <FinishCode> Java gives the fin set a null finish, and the
///   next save of the design dies of a NullPointerException, so that it cannot be saved. Here
///   the fin set keeps the finish Finish::NORMAL.
/// - The fin set is attached within the .ork loader's bounds (BaseHandler::fitsLoaderBounds(),
///   which counts its fins among the instances of the rocket), after Java's check of the parent;
///   the fin count is not bounded otherwise, since a fin set keeps at most 8 fins. OpenRocket has
///   no bound.
/// - Every number is read by BaseHandler::parseDouble(), which refuses a NaN and an infinity as a
///   text that is no number (decision L3 of the .ork loader), a coordinate of the <PointList>
///   too ("Fin point not in numeric format."). OpenRocket stores them.
/// - toCoordinates() is a public static function (Java: private, which the JUnit test calls by
///   reflection), and takes the point list as an optional (Java's null).
/// - The handler takes no warning set in its constructor, as Java's; Java's
///   IllegalArgumentException for a null parent cannot happen (it is a reference). A fin set
///   that cannot be attached dies at the end of endHandler() (Java leaves it to the garbage
///   collector).
class FinSetHandler final : public AbstractElementHandler
{
public:
    /// The handler of a <FinSet> or <CustomFinSet> of the parent @p c, of a file loaded with
    /// @p context; both must outlive the handler.
    FinSetHandler(const DocumentLoadingContext& context, RocketComponent& c);

    /// Plain text, for every element.
    [[nodiscard]] Result<ElementHandler*> openElement(std::string_view  element,
                                                      const Attributes& attributes,
                                                      WarningSet&       warnings) override;

    /// Reads one element of the fin set (see the class comment). Never fails.
    [[nodiscard]] Result<void> closeElement(std::string_view element, const Attributes& attributes,
                                            std::string_view content,
                                            WarningSet&      warnings) override;

    /// Makes the fin set and attaches it to the parent, or warns (see the class comment). Never
    /// fails.
    [[nodiscard]] Result<void> endHandler(std::string_view element, const Attributes& attributes,
                                          std::string_view content, WarningSet& warnings) override;

    /// The fin set of the values read so far, in no tree (see the class comment), or null for a
    /// shape code that is none of RockSim's three (OpenRocket bug 173: endHandler() warns). Each
    /// call makes a new one; the warnings of its point list go to @p warnings.
    [[nodiscard]] std::unique_ptr<FinSet> asOpenRocket(WarningSet& warnings) const;

    /// The points of the RockSim point list @p newPointList, "x0,y0|x1,y1|...", in millimetres,
    /// as QtRocket's fin points in metres (Java: private toCoordinates()). The list is split at
    /// '|' and each point at ',' as Java's String.split() splits (trailing empty parts dropped);
    /// a point of fewer than two parts gives "Invalid fin point pair." and one whose x or y is no
    /// number "Fin point not in numeric format.", and is passed over; a point (0, 0) right after
    /// another (0, 0) is dropped (RockSim sometimes saves a multitude of them); and when the last
    /// point is (0, 0) the list is reversed, since a fin's points run from the leading to the
    /// trailing end of its root chord. No list (nullopt) or an empty one gives no point.
    [[nodiscard]] static std::vector<Coordinate> toCoordinates(
        std::optional<std::string_view> newPointList, WarningSet& warnings);

private:
    /// Reads @p element, whose text is @p content, if it is one of the fin set's numbers or
    /// names; false when its number cannot be read (Java: the NumberFormatException).
    [[nodiscard]] bool closeFinSetElement(std::string_view element, std::string_view content);

    /// Reads @p element if it is one of the fin set's dimensions; false when its number cannot
    /// be read.
    [[nodiscard]] bool closeDimensionElement(std::string_view element, std::string_view content);

    /// Reads @p element if it is one of the fin set's masses, densities or CGs; false when its
    /// number cannot be read.
    [[nodiscard]] bool closeMassElement(std::string_view element, std::string_view content);

    /// Reads <Xb> or <LocationMode>; false when its number cannot be read.
    [[nodiscard]] bool closeLocationElement(std::string_view element, std::string_view content);

    /// Gives @p finSet the values of asOpenRocket() that every shape has.
    void applyCommonValues(FinSet& finSet) const;

    const DocumentLoadingContext* m_context;
    /// The parent component.
    RocketComponent* m_component;

    /// The name of the fin (Java: null until read).
    std::optional<std::string> m_name;
    /// The Rocksim fin shape code.
    int m_shapeCode{0};
    /// The location of the fin on its parent.
    double m_location{0.0};
    /// The OpenRocket Position which gives the absolute/relative positioning for location (Java:
    /// null until read; OpenRocket bug 174).
    std::optional<AxialMethod> m_axialMethod;
    /// The number of fins in this fin set.
    int m_finCount{0};
    /// The length of the root chord.
    double m_rootChord{0.0};
    /// The length of the tip chord.
    double m_tipChord{0.0};
    /// The length of the mid-chord (aka height). Stored from file, but not used.
    double m_midChordLen{0.0};
    /// The distance of the leading edge from root to top.
    double m_sweepDistance{0.0};
    /// The angle the fins have been rotated from the y-axis, if looking down the tube, in
    /// radians.
    double m_radialAngle{0.0};
    /// The thickness of the fins.
    double m_thickness{0.0};
    /// The finish of the fins (Java: null until read; OpenRocket bug 177).
    std::optional<Finish> m_finish;
    /// The shape of the tip.
    int m_tipShapeCode{0};
    /// The length of the TTW tab.
    double m_tabLength{0.0};
    /// The depth of the TTW tab.
    double m_tabDepth{0.0};
    /// The offset of the tab, from the front of the fin.
    double m_tabOffset{0.0};
    /// The elliptical semi-span (height).
    double m_semiSpan{0.0};
    /// The list of custom points (Java: null until read).
    std::optional<std::string> m_pointList;
    /// Override the Cg and mass.
    bool m_override{false};
    /// The overridden mass.
    double m_mass{0.0};
    /// The overridden Cg.
    double m_cg{0.0};
    /// The density of the material in the component.
    double m_density{0.0};
    /// The material name.
    std::string m_materialName;
    /// The Rocksim calculated mass.
    double m_calcMass{0.0};
    /// The Rocksim calculated cg.
    double m_calcCg{0.0};

    RockSimAppearanceBuilder m_appearanceBuilder;

    /// Checks whether the location is already loaded in or not.
    bool m_locationLoaded{false};
};

}  // namespace QtRocket

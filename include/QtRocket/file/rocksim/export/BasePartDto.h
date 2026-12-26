#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "QtRocket/material/Material.h"
#include "QtRocket/rocket/position/AxialMethod.h"

namespace QtRocket
{

class RockSimExportContext;
class RockSimXmlWriter;
class RocketComponent;

/// The base of the data transfer objects of the RockSim export's parts (OpenRocket's
/// file/rocksim/export/BasePartDTO, "the base class for all OpenRocket to RockSim conversions"):
/// the 21 elements every RockSim part has, taken from a component (BasePartDTO.java:121-219).
///
/// A data transfer object holds values, never its component: it is made from the component and
/// the export's context, and writes itself with write(), its elements in the order JAXB writes
/// Java's fields: a superclass's before its subclass's, each class's in declaration order. A
/// class adds its own in writeFields(), after calling its base's.
///
/// What the constructor takes from the component @p ec (RockSim's lengths are millimetres, its
/// masses grams; RockSimCommonConstants):
/// - SerialNo: the context's next serial number, taken first, so that a part's number is below
///   those of the parts attached to it.
/// - CalcCG the x of getCG(), CalcMass getComponentMass(), KnownCG getOverrideCGX(), KnownMass
///   getMass() (the override mass while the mass is overridden); UseKnownCG 1 when the CG or the
///   mass is overridden; Len getLength(), but 0 for a fin set; Name getName().
/// - Xb, where the part's front is: getAxialOffset(), which RockSim reads by the part's
///   LocationMode; for a part placed from the BOTTOM of its parent the offset negated (in RockSim
///   it grows to the front there); for one placed by its MIDDLE the offset its front has from
///   its parent's (RockSim has no such mode), and getPosition().x when it has no parent (a
///   detached clone of a cluster member keeps a valid position).
/// - For an ExternalComponent LocationMode, Density, DensityType, Material and FinishCode; for a
///   StructuralComponent and for a RecoveryDevice the first four (a recovery device's density is
///   a surface density, grams per square centimetre in RockSim). A material's name is written
///   without RockSimCommonConstants::kMaterialPrefix. Every other component (a mass component, a
///   shock cord, an assembly) keeps the defaults: LocationMode 0, no material.
/// - RadialAngle and RadialLoc of a RingComponent: getRadialDirection() in radians and
///   getRadialPosition().
/// - Color: the component's line colour (getColor()), or the default of its kind (the table in
///   BasePartDto.cpp; Java: DEFAULT_FIGURE_COLORS and black), as "rgb(r,g,b)".
/// - DiffuseColor, AbientColor and Opacity (the alpha over 255) from the paint of the
///   component's appearance; without an appearance DiffuseColor and Opacity from that line
///   colour, and no AbientColor.
///
/// Differences from Java:
/// - The serial number comes from the export's context (RockSimExportContext::
///   nextSerialNumber()), not from a static counter, so every constructor takes the context. A
///   context is never null here: Java's constructors without one are not ported.
/// - Java's default colours of a MassObject (black) and of a RecoveryDevice (red) are never
///   reached, as both are InternalComponents, whose row comes first: a parachute's Color is
///   rgb(170,0,100). Kept as Java has it.
/// - Java's branch for a part without any colour (Opacity 1.0, BasePartDTO.java:216-218) cannot
///   be reached, as the default colour is never null; it is not ported.
/// - Only the setters and getters something uses exist: setCalcCG() (RockSimDocumentDTOTest's
///   tree), getSerialNumber(), and for the classes of the parts, protected, the setters their
///   Java constructors call and getXb().
class BasePartDto
{
public:
    BasePartDto(const BasePartDto&)            = delete;
    BasePartDto(BasePartDto&&)                 = delete;
    BasePartDto& operator=(const BasePartDto&) = delete;
    BasePartDto& operator=(BasePartDto&&)      = delete;
    virtual ~BasePartDto()                     = default;

    /// Writes the part as one element, named elementName(), with its fields (writeFields()).
    void write(RockSimXmlWriter& writer) const;

    /// Sets CalcCG, in RockSim's millimetres.
    void setCalcCG(double theCalcCG) noexcept { m_calcCG = theCalcCG; }

    /// The serial number used to reference this component elsewhere in a RockSim file.
    [[nodiscard]] int getSerialNumber() const noexcept { return m_serialNumber; }

protected:
    /// A part with Java's defaults (BasePartDTO.java:50-91, :111-113) and the next serial number
    /// of @p context.
    explicit BasePartDto(RockSimExportContext& context);

    /// Copy constructor of sorts, that performs all common conversions for components: the next
    /// serial number of @p context and the values of @p ec the class comment lists.
    BasePartDto(const RocketComponent& ec, RockSimExportContext& context);

    /// The name of the part's element (Java: the class's @XmlRootElement).
    [[nodiscard]] virtual std::string_view elementName() const noexcept = 0;

    // Java's bean setters and getter that the constructors of the parts' classes call, each a
    // field of the base part in RockSim's units.
    void setKnownCG(double theKnownCG) noexcept { m_knownCG = theKnownCG; }
    void setUseKnownCG(int theUseKnownCG) noexcept { m_useKnownCG = theUseKnownCG; }
    void setXb(double theXb) noexcept { m_xb = theXb; }
    void setCalcMass(double theCalcMass) noexcept { m_calcMass = theCalcMass; }
    void setRadialLoc(double theRadialLoc) noexcept { m_radialLoc = theRadialLoc; }
    void setRadialAngle(double theRadialAngle) noexcept { m_radialAngle = theRadialAngle; }
    void setLocationMode(int theLocationMode) noexcept { m_locationMode = theLocationMode; }
    void setLen(double theLen) noexcept { m_len = theLen; }
    void setDensity(double theDensity) noexcept { m_density = theDensity; }
    void setDensityType(int theDensityType) noexcept { m_densityType = theDensityType; }
    void setMaterial(std::string_view theMaterial) { m_material = theMaterial; }
    [[nodiscard]] double getXb() const noexcept { return m_xb; }

    /// Writes the part's fields into its open element: here the 21 of every part. A subclass
    /// writes its base's first, then its own.
    virtual void writeFields(RockSimXmlWriter& writer) const;

private:
    /// BasePartDTO.java:123-151: the masses, the CGs, the length, the name and Xb.
    void convertMassAndPosition(const RocketComponent& ec);
    /// BasePartDTO.java:153-188: the location mode, the material and the finish.
    void convertMaterial(const RocketComponent& ec);
    /// BasePartDTO.java:190-194: a ring component's radial position.
    void convertRadialPosition(const RocketComponent& ec);
    /// BasePartDTO.java:196-218: the colours and the opacity.
    void convertColors(const RocketComponent& ec);

    /// What the three branches of BasePartDTO.java:153-188 share: the location mode of
    /// @p method, and the density (times @p densityFactor), density type and name of
    /// @p material.
    void setPlacedMaterial(AxialMethod method, const Material& material, double densityFactor);

    // Java's fields, in their order (JAXB's order of the elements).
    double                     m_knownMass{0.0};
    double                     m_density{0.0};
    std::string                m_material;
    std::string                m_name;
    double                     m_knownCG{0.0};
    int                        m_useKnownCG{1};
    double                     m_xb{0.0};
    double                     m_calcMass{0.0};
    double                     m_calcCG{0.0};
    int                        m_densityType{0};
    double                     m_radialLoc{0.0};
    double                     m_radialAngle{0.0};
    double                     m_opacity{1.0};
    std::optional<std::string> m_diffuseColor;
    std::optional<std::string> m_ambientColor;
    int                        m_locationMode{0};
    double                     m_len{0.0};
    int                        m_finishCode{0};
    int                        m_serialNumber;
    std::optional<std::string> m_color;
};

}  // namespace QtRocket

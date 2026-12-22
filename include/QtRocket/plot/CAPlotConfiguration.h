#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "QtRocket/componentanalysis/CADataBranch.h"
#include "QtRocket/componentanalysis/CADataType.h"
#include "QtRocket/plot/PlotConfiguration.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket
{

class CADomainDataType;
class RocketComponent;

// Instantiated once, in CAPlotConfiguration.cpp.
extern template class PlotConfiguration<CADataType, CADataBranch>;

/// What one component analysis plot shows (OpenRocket's swing
/// gui/dialogs/componentanalysis/CAPlotConfiguration): a PlotConfiguration over the data of a
/// parameter sweep (CAParameterSweep's CADataBranch), the domain one of the four domain parameters
/// (CADomainDataType) and each row a data type (CADataType) of the components chosen for it. The
/// Plot / Export tab's plot panel edits it; CAPlotModel is the plot it makes.
///
/// Components: every row has the components chosen for it, by id (Java: a list of the
/// RocketComponents), in the order chosen, or none chosen yet (nullopt; Java: null, which a new row
/// has until the panel's row selector chooses for it: CAPlotTypeSelector's
/// retainValidComponentsOrRocket(), here retainValidComponentsOrRocket()). They stay aligned with
/// the rows: the two addPlotDataType() and removePlotDataType() override the base class' (each
/// calls the base's first), so that a row's components move with it, also when the configuration
/// is edited through the base (the plot panel's edits). Ids, never pointers: the dialog is modeless
/// and lives across undo and deletions, which replace or remove components; a component that is
/// gone, or inactive, has no column in a later sweep, which leaves it out of the plot (CAPlotModel,
/// bug 132).
///
/// The axes' ranges (calculateAxisBounds(), Java's override): every row's range is that of its
/// chosen components' columns in the first branch, each column's running minimum and maximum
/// (CADataBranch::getMinimum() and getMaximum() of the type and the component, in the row's unit),
/// and of every later branch with points its own column of the type (the base class' getMinimum()
/// and getMaximum(), which hold no component's values: NaN in a sweep). Where no extreme is
/// special, Java's Math.min and Math.max decide (signed zeros included). The rest of the fitting
/// is the base class'.
///
/// The presets (defaultConfigurations(): Java's DEFAULT_CONFIGURATIONS) and the "Custom"
/// configuration the plot panel shows beside them (customConfiguration(): CAPlotPanel's
/// CUSTOM_CONFIGURATION) are made anew on every call, in the default units of the moment.
///
/// A value type; a copy (and cloneConfiguration()) copies the rows' components (Java's
/// cloneConfiguration(): a new list per row, null kept).
///
/// Deviations from OpenRocket:
/// - OpenRocket bug 131, fixed: Java starts a row's maximum at Double.MIN_VALUE (the smallest
///   positive double, CAPlotConfiguration.java:91-92), so the axis of a row whose values are all
///   negative reaches 0 (values from -5 to -4 get the axis [-5.15, 0.15] instead of
///   [-5.03, -3.97]; the total roll coefficient over the angles of attack at a roll rate is such
///   a row), which also scores the automatic axes on the wrong range. Here a row's minimum and
///   maximum start with no value.
/// - Bug 131's NaN case, fixed as bug 46 of the base class: a chosen component whose column has
///   NaN extremes (no column: a component gone or inactive; or only NaN values) makes Java's
///   Math.min and Math.max NaN and drops the row from its axis; here a NaN extreme is ignored.
/// - OpenRocket bug 171, fixed (a crash found while porting): an infinite extreme. The running
///   minimum or maximum of a column can be infinite (the roll damping at Mach 0 of a design with
///   tube fins; the rocket's roll columns keep it even though no point of theirs shows it, see
///   CAParameterSweep), which gives the axis an infinite range; JFreeChart then refuses to draw the
///   chart at all ("Must be finite.", an error at every repaint of OpenRocket's plot dialog). Here
///   an infinite extreme is replaced by the smallest (largest) finite value of the column, or
///   ignored when the column has none, so that the axis spans every point that can be drawn.
/// - A row without components chosen (nullopt) adds no range and no series, where Java fails
///   (NullPointerException); the plot panel always chooses before it plots.
/// - Indices are std::size_t; a row index beyond the last row is a BugError (Java:
///   IndexOutOfBoundsException), as are the base class' programming errors.
/// - getComponentNames() takes the design to look the ids up in; a component it does not hold has
///   an empty name (Java's null component).
class CAPlotConfiguration : public PlotConfiguration<CADataType, CADataBranch>
{
public:
    using Base = PlotConfiguration<CADataType, CADataBranch>;

    /// The components chosen for a row, by id, in the order chosen; nullopt: none chosen yet
    /// (Java's null).
    using Components = std::optional<std::vector<Uuid>>;

    /// The translation key and the English text (OpenRocket's messages.properties, HTML included)
    /// of the preset's name (CAPlotConfiguration.TotalCD).
    static constexpr std::string_view kTotalCDNameKey = "CAPlotConfiguration.TotalCD";
    static constexpr std::string_view kTotalCDName =
        "<html>Total C<sub>D</sub> vs. Mach number</html>";

    /// The translation key and the English text of the "Custom" configuration's name
    /// (simplotpanel.CUSTOM: Java's PlotPanel.CUSTOM).
    static constexpr std::string_view kCustomNameKey = "simplotpanel.CUSTOM";
    static constexpr std::string_view kCustomName    = "Custom";

    /// A configuration named @p name over @p domainType (in its unit group's default unit), with
    /// no rows (Java: CAPlotConfiguration(String, CADomainDataType)).
    CAPlotConfiguration(std::string name, const CADomainDataType& domainType);

    /// A configuration named @p name over the Mach number (Java: CAPlotConfiguration(String)).
    explicit CAPlotConfiguration(std::string name);

    /// A configuration named @p name, the English text of the translation key @p nameKey, over
    /// @p domainType.
    CAPlotConfiguration(std::string name, std::string nameKey, const CADomainDataType& domainType);

    ~CAPlotConfiguration() override                            = default;
    CAPlotConfiguration(const CAPlotConfiguration&)            = default;
    CAPlotConfiguration& operator=(const CAPlotConfiguration&) = default;
    CAPlotConfiguration(CAPlotConfiguration&&)                 = default;
    CAPlotConfiguration& operator=(CAPlotConfiguration&&)      = default;

    /// The presets of the Plot / Export tab's plot panel, in its order (Java:
    /// DEFAULT_CONFIGURATIONS): one, "Total CD vs. Mach number" (kTotalCDName, kTotalCDNameKey)
    /// over the Mach number, its one row the total CD (CADataTypeId::TOTAL_CD) on the left axis in
    /// its unit group's default unit, without components chosen (the panel's row selector chooses
    /// the rocket: retainValidComponentsOrRocket()).
    [[nodiscard]] static std::vector<CAPlotConfiguration> defaultConfigurations();

    /// The "Custom" configuration (kCustomName, kCustomNameKey) over the Mach number, without rows,
    /// which stands for any configuration that is not a preset in the panel's list (Java:
    /// CAPlotPanel.CUSTOM_CONFIGURATION).
    [[nodiscard]] static CAPlotConfiguration customConfiguration();

    //// The rows and their components

    /// Adds a row (the base class') without components chosen. Java's override.
    void addPlotDataType(const CADataType& type) override;

    /// Adds a row on @p axis (the base class') without components chosen. Java's override.
    /// @throws BugError when @p axis is above 1
    void addPlotDataType(const CADataType& type, int axis) override;

    /// Removes row @p index (the base class') with its components. Java's override.
    /// @throws BugError when there is no row @p index
    void removePlotDataType(std::size_t index) override;

    /// The components chosen for row @p index (Java: getComponents()).
    /// @throws BugError when there is no row @p index
    [[nodiscard]] const Components& getComponents(std::size_t index) const;

    /// Chooses @p components for row @p index (Java: setPlotDataComponents()).
    /// @throws BugError when there is no row @p index
    void setPlotDataComponents(std::size_t index, Components components);

    /// The names of the components chosen for row @p index, in order, each looked up by id in the
    /// tree of @p root (RocketComponent::findComponent()): its name, or empty when the tree does
    /// not hold it (Java: getComponentNames(), "" for a null component). None when no component is
    /// chosen.
    /// @throws BugError when there is no row @p index
    [[nodiscard]] std::vector<std::string> getComponentNames(std::size_t            index,
                                                             const RocketComponent& root) const;

    /// A copy of this configuration, its rows' components included, as a CAPlotConfiguration.
    [[nodiscard]] std::unique_ptr<Base> cloneConfiguration() const override;

    /// The components a row keeps when its type changes (Java: CAPlotTypeSelector's
    /// retainValidComponentsOrRocket(), static): those of @p selectedComponents that
    /// @p componentsForType holds (by id), in their order; when none is, the rocket of
    /// @p componentsForType (a component of the kind ComponentKind::ROCKET: the rocket's total,
    /// which every type has), else its first component. @p componentsForType is what
    /// CADataType::calculateComponentsForType() gives for the row's new type; an empty
    /// @p selectedComponents stands for none chosen (Java's null).
    /// @throws BugError when @p componentsForType is empty (Java: IndexOutOfBoundsException) or
    ///         holds a null pointer
    [[nodiscard]] static std::vector<Uuid> retainValidComponentsOrRocket(
        std::span<const Uuid>                   selectedComponents,
        std::span<const RocketComponent* const> componentsForType);

protected:
    /// Widens the axes (cleared by fitAxes()) to every row's range over @p data (see the class
    /// comment): the chosen components' columns of the first branch, and the type's own column of
    /// every later branch with points. Java's override, with bug 131 and its NaN case fixed and the
    /// infinite extremes replaced (OpenRocket bug 171; see the class comment).
    /// @throws BugError when a row is on an automatic axis, when @p data holds a null pointer, or
    ///         when the configuration has rows and @p data is empty
    void calculateAxisBounds(std::span<const CADataBranch* const> data) override;

private:
    /// @throws BugError when there is no row @p index
    void checkComponentsRow(std::size_t index) const;

    /// The components of each row, aligned with the rows.
    std::vector<Components> m_components;
};

}  // namespace QtRocket

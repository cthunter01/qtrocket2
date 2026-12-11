#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include <QObject>
#include <QString>
#include <QWidget>

#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/plot/SimulationPlotConfiguration.h"

class QComboBox;
class QPushButton;
class QScrollArea;
class QVBoxLayout;

namespace QtRocket
{
class DataType;
class Unit;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class DataTypeAdapter;
class DataTypeComboBox;
class PlotTypeSelector;
class UnitSelector;

/// The plot configuration panel (OpenRocket's PlotPanel<T, B, G, C, S>, swing gui/plot/): the part
/// of a plot tab that edits what a plot shows, its configuration. It is generic over the kind of
/// data type and the configuration: this non-template base holds the widgets, the edits and the
/// signal, and sees the configuration only over DataType (the private pure virtual functions
/// below); TypedPlotPanel<C> holds the configuration C itself (a PlotConfiguration<T, B>) with its
/// presets and implements them. A DataTypeAdapter tells the kind of data type (its groups, texts
/// and equality) to the panel, its rows and their combo boxes. PlotPanel is the panel of the
/// simulations' plot tab (SimulationPlotConfiguration of FlightDataTypes), SimulationPlotPanel the
/// tab itself; Milestone 7's component analysis has its own (below).
///
/// From top to bottom:
/// - "Preset plot configurations:" (simplotpanel.lbl.Presetplotconf) and the preset box
///   ("configurationSelector"): the presets, the last of them the custom configuration ("Custom",
///   which only stands for any configuration that is not a preset). Choosing a preset (Java's item
///   listener) makes the configuration a copy of it in the default units (TypedPlotPanel::
///   setConfiguration() of PlotConfiguration::resetUnits()), then shows it (updatePlots());
///   choosing "Custom" changes nothing (not even the configuration's name). Then kPresetGap, and a
///   separator.
/// - Unless the panel is made without it (XAxisLine::NONE): "X axis type:" (simplotpanel.lbl.
///   Xaxistype), the domain type ("domainTypeSelector", a DataTypeComboBox of the X types),
///   "Unit:" (simplotpanel.lbl.Unit) and its unit ("domainUnitSelector", a UnitSelector over the
///   type's unit group, at least PlotTypeSelector::kUnitSelectorWidth wide), each a compact gap
///   after the one before (PlotTypeSelector::kUnrelatedGap: Java's "gapright unrel" in a split
///   cell), then the extra X widgets (growing; the first on this line, the others on lines of
///   their own).
/// - "Y axis types:" (simplotpanel.lbl.Yaxistypes) over a scroll area of the rows
///   ("typeSelectorPanel": a PlotTypeSelector per row of the configuration, from the top), at
///   least kYPanelMinimumWidth wide, and beside it, a paragraph gap further, the extra Y widgets,
///   one below the other; both share the panel's width and take its height.
/// - "New Y axis plot type" (simplotpanel.but.NewYaxisplottype, "newYAxisBtn"), at the left: adds a
///   row (newYAxisPlotType()).
///
/// The edits (Java's listeners, which do nothing while the panel itself sets its controls:
/// isModifying()): the domain type sets the configuration's domain and its unit selector's group,
/// and makes the configuration "Custom" (setToCustom()); the domain unit sets the domain's unit; a
/// row's type sets the row's type and its unit selector's group (the unit: the group's default
/// when the group changed), and makes it "Custom"; a row's unit and axis set them (no "Custom");
/// a row's remove button removes it and makes the configuration "Custom". Programming errors in
/// them are reported through Guard.
///
/// OpenRocket's behaviour, kept (Java's own, though they look like slips): setConfiguration() does
/// not change the preset box, so a preset whose types the data lacks shows the preset while the
/// configuration is "Custom"; and choosing "Custom" keeps the configuration's name.
///
/// For a subclass (Java's protected members): the subclass makes its extra widgets as its
/// children, then calls build() once (the constructors leave the layout to it: DeferredBuild);
/// createSelector() makes a row and addSelectionListeners() connects its edits (a subclass's own
/// connected before the panel's are called first); updatePlots() shows the configuration again;
/// setToCustom() and Modifying are Java's. Milestone 7's component analysis panel (run 2's
/// CAPlotPanel, a TypedPlotPanel<CAPlotConfiguration> over a DataTypeAdapter of the CADataTypes)
/// is made with XAxisLine::NONE (Java's CAPlotPanel overrides addXAxisSelector() to add nothing:
/// its dialog shows the X axis) and one X type, the selected parameter; it overrides
/// createSelector() (a CAPlotTypeSelector with the components of the row's type and the row's
/// chosen components, as PlotTypeSelector's comment says) and addSelectionListeners() (the
/// panel's, then the row's type change to the components of its new type and the row's component
/// selection into the configuration's components of the row, unless isModifying()); its
/// setXAxis() sets the configuration's domain (TypedPlotPanel::configuration()) and calls
/// setToCustom(), unless isModifying(). Its configuration's own addPlotDataType() and
/// removePlotDataType() (which keep the rows' components) are called on the CAPlotConfiguration
/// itself (TypedPlotPanel holds it by its type).
///
/// Deviations from OpenRocket:
/// - Removing the last row works (Java's plot tab fails there with an internal error: the core's
///   PlotConfiguration, an OpenRocket bug fixed in Milestone 4's run 1).
/// - The generic parameters are a DataTypeAdapter and TypedPlotPanel's configuration type (Java:
///   PlotPanel<T, B, G, C, S>); the rows' type S is whatever createSelector() makes. The extra
///   widgets are given to the deferred constructor's build() (Java: arrays given to the
///   constructor, null for none), and the custom configuration is the last preset (Java: a
///   separate argument, which OpenRocket's callers all make the last preset). Java's
///   PlotConfigurationListener is configurationChanged(); Java's overridable addXAxisSelector() is
///   the constructor's XAxisLine.
/// - The rows of an earlier updatePlots() are hidden and deleted later (deleteLater()), not at
///   once.
/// - Not ported: doPlot() (Java's base throws "Not implemented"; SimulationPlotPanel has its own)
///   and setDefaultConfiguration() (Java keeps a default it never reads; the subclasses keep their
///   own: GuiServices::plotDefaults()).
class GenericPlotPanel : public QWidget
{
    Q_OBJECT

public:
    /// The data types of the X and Y axes, of the kind of the panel's adapter.
    using DataTypes = std::vector<const DataType*>;

    /// The most rows a configuration may get through New Y axis plot type (simplotpanel.
    /// OptionPane.lbl1, "A maximum of 15 plots is allowed.").
    static constexpr std::size_t kMaximumPlots = 15;
    /// "wrap 20lp": the gap below the preset box, px.
    static constexpr int kPresetGap = 20;
    /// "wmin 400lp": the least width of the rows' panel, px.
    static constexpr int kYPanelMinimumWidth = 400;
    /// The name and its translation key setToCustom() gives the configuration (Java: PlotPanel.
    /// CUSTOM, simplotpanel.CUSTOM), the same as the custom configuration's of the simulations'
    /// plots.
    static constexpr std::string_view kCustomName    = SimulationPlotConfiguration::kCustomName;
    static constexpr std::string_view kCustomNameKey = SimulationPlotConfiguration::kCustomNameKey;

    /// Whether the panel shows the X axis line (Java: addXAxisSelector(), which CAPlotPanel
    /// overrides to add nothing).
    enum class XAxisLine
    {
        SHOWN,
        NONE,
    };

    ~GenericPlotPanel() override;
    GenericPlotPanel(const GenericPlotPanel&)            = delete;
    GenericPlotPanel& operator=(const GenericPlotPanel&) = delete;
    GenericPlotPanel(GenericPlotPanel&&)                 = delete;
    GenericPlotPanel& operator=(GenericPlotPanel&&)      = delete;

    /// Shows the configuration (Java's protected updatePlots()): the domain type and unit (with the
    /// X axis line), and the rows, made again (createSelector(), addSelectionListeners()).
    virtual void updatePlots();

    /// Adds a row of the first Y type that is neither the domain type nor a row's
    /// (DataTypeAdapter::equals()), or of the first Y type when every one is used, on an automatic
    /// axis, makes the configuration "Custom" and shows it (New Y axis plot type). With
    /// kMaximumPlots rows already, it shows the error "A maximum of 15 plots is allowed.", titled
    /// "Cannot add plot" (simplotpanel.OptionPane.lbl1, lbl2), instead.
    void newYAxisPlotType();

    /// The kind of the panel's data types.
    [[nodiscard]] const DataTypeAdapter& adapter() const noexcept { return *m_adapter; }
    /// The X and Y axis types.
    [[nodiscard]] const DataTypes& typesX() const noexcept { return m_typesX; }
    [[nodiscard]] const DataTypes& typesY() const noexcept { return m_typesY; }
    /// The index of the custom configuration in the presets and the preset box: the last.
    [[nodiscard]] std::size_t customIndex() const { return presetCount() - 1; }

    /// The controls (see the class comment).
    [[nodiscard]] QComboBox& configurationSelector() const noexcept { return *m_presetBox; }
    /// Whether the panel shows the X axis line (the constructor's XAxisLine::SHOWN).
    [[nodiscard]] bool hasXAxisLine() const noexcept { return m_domainTypeSelector != nullptr; }
    /// The X axis line's type and unit.
    /// @throws BugError when the panel has no X axis line
    [[nodiscard]] DataTypeComboBox& domainTypeSelector() const;
    [[nodiscard]] UnitSelector&     domainUnitSelector() const;
    [[nodiscard]] QWidget&     typeSelectorPanel() const noexcept { return *m_typeSelectorPanel; }
    [[nodiscard]] QPushButton& newYAxisButton() const noexcept { return *m_newYAxisButton; }

    /// The rows shown, one per row of the configuration as updatePlots() made them.
    [[nodiscard]] std::size_t selectorCount() const noexcept { return m_selectors.size(); }
    /// Row @p index.
    /// @throws BugError when there is no row @p index
    [[nodiscard]] PlotTypeSelector& selector(std::size_t index) const;

    /// The text the preset box shows for a configuration named @p name, the English text of the
    /// translation key @p nameKey: the name in the user's language (translatedEnumText() of the
    /// key, or the name as it is without a key).
    [[nodiscard]] static QString nameText(const std::string& name, const std::string& nameKey);

Q_SIGNALS:
    /// Another configuration became the one edited (TypedPlotPanel::setConfiguration(); Java:
    /// PlotConfigurationListener.onPlotConfigurationChanged()).
    void configurationChanged();

protected:
    /// The tag of the constructor that leaves the layout to build().
    struct DeferredBuild
    { };

    /// The extra widgets (Java's extraWidgetsX and extraWidgetsY): made by the subclass as its
    /// children; build() takes them into its layout.
    struct Extras
    {
        /// After the domain unit, growing: the first on the X axis line, each other on a line of
        /// its own below it, kUnrelatedGap apart (Java: "growx, wrap unrel", the last "growx,
        /// wrap"). None: the line ends there, kUnrelatedGap above the rows (Java: an empty label,
        /// "wrap unrel"). Without the X axis line, none may be given.
        std::vector<QWidget*> xWidgets;
        /// Beside the rows, one below the other, at the top (Java: "growx, wrap rel" in a panel
        /// that fills the rest of its height). None: the rows take the whole width.
        std::vector<QWidget*> yWidgets;
    };

    /// The panel's controls, made but neither filled nor laid out, with the X axis line unless
    /// @p xAxisLine is NONE: @p typesX and @p typesY of the kind @p adapter knows (which must
    /// outlive the panel), asking its questions (the limit of the rows) through @p services'
    /// prompts. The configuration is the subclass's (TypedPlotPanel): build() fills the controls
    /// from it once the subclass is made. No row is shown before updatePlots() (Java's PlotPanel
    /// calls it only from its subclass).
    /// @throws BugError when @p typesX or @p typesY is empty, or holds a null type
    GenericPlotPanel(DeferredBuild deferred, const GuiServices& services,
                     const DataTypeAdapter& adapter, XAxisLine xAxisLine, DataTypes typesX,
                     DataTypes typesY, QWidget* parent);

    /// Fills the controls from the configuration and the presets (the preset of the
    /// configuration's name chosen, the domain type and unit) and lays them and @p extras out
    /// (once).
    /// @throws BugError when called again, for a null extra widget, or for extra X widgets without
    /// the X axis line
    void build(const Extras& extras);

    [[nodiscard]] const GuiServices& services() const noexcept { return m_services; }

    /// Whether the panel is setting its controls itself (Java: modifying > 0): the edits'
    /// listeners do nothing then.
    [[nodiscard]] bool isModifying() const noexcept { return m_modifying > 0; }

    /// The panel sets its controls while it lives (Java: modifying++ ... modifying--).
    class Modifying
    {
    public:
        explicit Modifying(GenericPlotPanel& panel) noexcept : m_panel(&panel)
        {
            ++m_panel->m_modifying;
        }
        ~Modifying() { --m_panel->m_modifying; }
        Modifying(const Modifying&)            = delete;
        Modifying& operator=(const Modifying&) = delete;
        Modifying(Modifying&&)                 = delete;
        Modifying& operator=(Modifying&&)      = delete;

    private:
        GenericPlotPanel* m_panel;
    };

    /// Names the configuration "Custom" (kCustomName) and chooses the custom configuration in the
    /// preset box, which does nothing then (Java: setToCustom()).
    void setToCustom();

    /// Java's setConfiguration() after its copy of the configuration (TypedPlotPanel's): the
    /// domain type becomes the first X type unless it is one of them (DataTypeAdapter::equals()),
    /// the rows whose type is not one of the Y types are removed, and when either happened the
    /// configuration is named "Custom" (the preset box keeps its choice).
    void adjustConfiguration();

    /// Makes the row @p index of @p type, @p unit and @p axis (the configuration's), a child of
    /// @p parent (Java: createSelector()): a PlotTypeSelector of the Y types.
    [[nodiscard]] virtual PlotTypeSelector* createSelector(std::size_t index, const DataType& type,
                                                           const Unit& unit, int axis,
                                                           QWidget* parent);

    /// Connects the edits of row @p index, @p selector (Java: addSelectionListeners(); see the
    /// class comment). A subclass that connects its own before calling this has them called first.
    virtual void addSelectionListeners(PlotTypeSelector& selector, std::size_t index);

private:
    //// The configuration and the presets, seen over DataType (TypedPlotPanel implements them).

    /// The number of rows, and row @p index's type, unit and axis.
    [[nodiscard]] virtual std::size_t     rowCount() const                 = 0;
    [[nodiscard]] virtual const DataType& rowType(std::size_t index) const = 0;
    [[nodiscard]] virtual const Unit&     rowUnit(std::size_t index) const = 0;
    [[nodiscard]] virtual int             rowAxis(std::size_t index) const = 0;
    /// PlotConfiguration::addPlotDataType(), setPlotDataType(), setPlotDataUnit(),
    /// setPlotDataAxis() and removePlotDataType().
    virtual void addRow(const DataType& type)                        = 0;
    virtual void setRowType(std::size_t index, const DataType& type) = 0;
    virtual void setRowUnit(std::size_t index, const Unit& unit)     = 0;
    virtual void setRowAxis(std::size_t index, int axis)             = 0;
    virtual void removeRow(std::size_t index)                        = 0;
    /// The domain's type and unit, and PlotConfiguration::setDomainAxisType() and
    /// setDomainAxisUnit().
    [[nodiscard]] virtual const DataType& domainType() const                  = 0;
    [[nodiscard]] virtual const Unit&     domainUnit() const                  = 0;
    virtual void                          setDomainType(const DataType& type) = 0;
    virtual void                          setDomainUnit(const Unit& unit)     = 0;
    /// Names the configuration kCustomName with kCustomNameKey.
    virtual void nameCustom() = 0;
    /// The number of presets (the custom configuration the last), preset @p index's text in the
    /// preset box (nameText()), whether its name is the configuration's, and choosing it (a copy
    /// in the default units becomes the configuration: TypedPlotPanel::setConfiguration()).
    [[nodiscard]] virtual std::size_t presetCount() const                           = 0;
    [[nodiscard]] virtual QString     presetText(std::size_t index) const           = 0;
    [[nodiscard]] virtual bool        isConfigurationNamed(std::size_t index) const = 0;
    virtual void                      choosePreset(std::size_t index)               = 0;

    /// The edits of the X axis and of the row @p index.
    void domainTypeSelected();
    void domainUnitSelected();
    void presetSelected(int index);
    void typeSelected(PlotTypeSelector& selector, std::size_t index);
    void unitSelected(PlotTypeSelector& selector, std::size_t index);
    void axisSelected(PlotTypeSelector& selector, std::size_t index);
    void removeSelected(std::size_t index);

    /// Whether @p types holds a type equal to @p type (Java: Utils.contains(), equals()).
    [[nodiscard]] bool contains(const DataTypes& types, const DataType& type) const;

    /// The preset box filled and connected; the X axis line's controls set and connected.
    void fillPresetBox();
    void fillXAxisLine();
    /// Adds the X axis line (with @p xWidgets) and the Y axis area (the rows beside @p yWidgets)
    /// to the panel's @p layout.
    void layOutXAxisLine(QVBoxLayout& layout, const std::vector<QWidget*>& xWidgets);
    void layOutYAxisArea(QVBoxLayout& layout, const std::vector<QWidget*>& yWidgets);

    GuiServices                    m_services;
    const DataTypeAdapter*         m_adapter;
    DataTypes                      m_typesX;
    DataTypes                      m_typesY;
    int                            m_modifying = 0;
    QComboBox*                     m_presetBox;
    DataTypeComboBox*              m_domainTypeSelector;
    UnitSelector*                  m_domainUnitSelector;
    QScrollArea*                   m_typeSelectorScroll;
    QWidget*                       m_typeSelectorPanel;
    QVBoxLayout*                   m_typeSelectorLayout;
    QPushButton*                   m_newYAxisButton;
    std::vector<PlotTypeSelector*> m_selectors;
    bool                           m_built = false;
};

}  // namespace QtRocket::Gui

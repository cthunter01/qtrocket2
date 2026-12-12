#pragma once

#include <memory>
#include <optional>
#include <vector>

#include <QObject>
#include <QWidget>

#include "QtRocket/componentanalysis/CADataBranch.h"
#include "QtRocket/componentanalysis/CADomainRange.h"
#include "QtRocket/componentanalysis/CAParameterSweep.h"
#include "QtRocket/gui/dialogs/componentanalysis/CAComponentChooser.h"
#include "QtRocket/gui/dialogs/componentanalysis/CAExportPanel.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/widgets/BindingScope.h"
#include "QtRocket/plot/CAPlotConfiguration.h"
#include "QtRocket/util/Signal.h"

class QComboBox;
class QPushButton;
class QTabWidget;
class QVBoxLayout;

namespace QtRocket
{
class AerodynamicCalculator;
class CADataType;
class CADomainDataType;
class CAParameters;
class OpenRocketDocument;
class Rocket;
class Unit;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class CAPlotPanel;
class DoubleBinding;
class UnitSelector;
class UnitSpinBox;

/// The Plot / Export tab of the component analysis dialog (OpenRocket's
/// ComponentAnalysisPlotExportPanel, swing gui/dialogs/componentanalysis/): the parameter sweep
/// (CAParameterSweep) over a range of one of the four domain parameters, plotted (the inner tab
/// "Plot", CAPlotPanel, and CAPlotDialog) or exported to a CSV file (the inner tab "Export",
/// CAExportPanel), of the design's rocket at the General tab's conditions (its CAParameters, its
/// calculator).
///
/// - "X axis configuration" (a titled box, at the top): "X axis:" and the domain parameter
///   ("parameterSelector": Wind direction, Mach number, Angle of attack, Roll rate, the order of
///   CADomainDataType::allDomainTypes(); the Mach number at first), "Minimum:" ("minSpinner",
///   "minUnitSelector"), "Maximum:" ("maxSpinner", "maxUnitSelector") and "Step size:"
///   ("deltaSpinner", "deltaUnitSelector"), each with OpenRocket's tooltip. The spinners edit the
///   selected parameter's range (CADomainRange, one per domain parameter, kept by the dialog's
///   session across designs: ranges(), Java's static CADomainDataType fields): the minimum and
///   the maximum between the parameter's default bounds and bounding each other (DoubleBinding's
///   setMaxBinding() and setMinBinding(): Java's setMaxModel() and setMinModel()), the step at
///   least the parameter's smallest step. Choosing a parameter (and a plot configuration's
///   domain, when a preset is chosen) shows its range in the default units (Java's
///   updateModels(): new models), and makes it the plot's domain (CAPlotPanel::setXAxis()).
/// - The inner tabs ("tabbedPane"): "Plot" (CAPlotPanel "plotTab": the types offered, the
///   selected parameter as its X type) and "Export" (CAExportPanel "exportTab").
/// - The OK button (okButton(), "okButton"), which the dialog puts beside its Close button and
///   shows only on this tab: "Plot" or "Export" after the inner tab; doPlot() or doExport().
///
/// The types offered (Java's getValidTypes()): the data types of CADataType::allTypes() that have
/// components when the tab is made (the rocket has every one). The sweep (runParameterSweep()):
/// CAParameterSweep::sweep() of the selected parameter over its range at the General tab's
/// conditions now (OpenRocket bug 128: Java sweeps a copy of the parameters made when the dialog
/// opened, sharing their listeners; here the sweep never drives the design view), synchronously
/// under the wait cursor (decision O-M7-2); an Error (a stage selection the force analysis cannot
/// handle) is shown, and nothing is plotted or exported.
///
/// The kept settings (Settings, Java's): the parameter, the inner tab, the plot configuration (its
/// rows' components by id), the export's ticks, units and components, the range's units; the
/// ranges themselves (Ranges) apart, as they outlive a design (Java's statics).
///
/// Deviations from OpenRocket:
/// - OpenRocket bug 130, fixed: Java bounds the Minimum and Maximum spinners by the values of the
///   static domain types that the user wrote last (ComponentAnalysisPlotExportPanel.java:255-257),
///   so that a range narrowed can never be widened again until OpenRocket restarts; here the
///   bounds are the parameter's default range (CADomainDataType's constants), and the range the
///   user set is a CADomainRange kept by the session.
/// - OpenRocket bug 128 (above) and bug 132 (CAPlotPanel::retainValidComponents(),
///   CAExportPanel::retainValidComponents()): a component chosen for a plot or an export that was
///   removed or made inactive since is dropped (a row or variable left with none gets the rocket);
///   Java's Plot fails with an IndexOutOfBoundsException, its Export with a NullPointerException.
/// - The tab's height is at least 500 pixels (Java: "height 500px!", exactly).
/// - The sweep's Error is shown, titled "Component analysis" (Java fails with a
///   NullPointerException at every sweep: OpenRocket bug 135, which run 1 fixed in the core).
class ComponentAnalysisPlotExportPanel final : public QWidget
{
    Q_OBJECT

public:
    /// The index of the inner tab "Plot" (PLOT_IDX) and "Export" (EXPORT_IDX).
    static constexpr int kPlotIndex   = 0;
    static constexpr int kExportIndex = 1;
    /// Java's "height 500px!".
    static constexpr int kHeight = 500;

    /// The sweep ranges the user set, one per domain parameter (Java: the static
    /// CADomainDataType's min, max and delta that the spinners write): what a later dialog, of any
    /// design, starts from.
    class Ranges
    {
    public:
        /// The default range of every domain parameter.
        Ranges();

        /// The range of @p type.
        [[nodiscard]] const CADomainRange& of(const CADomainDataType& type) const;
        [[nodiscard]] CADomainRange&       of(const CADomainDataType& type);

        [[nodiscard]] bool operator==(const Ranges& other) const = default;

    private:
        /// In the order of CADomainDataType::allDomainTypes().
        std::vector<CADomainRange> m_ranges;
    };

    /// What the tab keeps for the next dialog of the same design (Java's Settings).
    struct Settings
    {
        /// The domain parameter selected; null for the Mach number.
        const CADomainDataType* selectedParameter{nullptr};
        /// The inner tab (kPlotIndex, kExportIndex).
        int selectedTab{kPlotIndex};
        /// A copy of the plot configuration (its rows' components by id); nullopt for the preset.
        std::optional<CAPlotConfiguration> plotConfiguration;
        /// The export's.
        CAExportPanel::Settings exportSettings;
        /// The units of the Minimum, Maximum and Step size of the selected parameter; null for the
        /// default unit.
        const Unit* minUnit{nullptr};
        const Unit* maxUnit{nullptr};
        const Unit* deltaUnit{nullptr};

        /// Equal parameters, tabs, export settings and units, and plot configurations of the same
        /// name, domain, domain unit and rows (types, units, axes, components).
        [[nodiscard]] bool operator==(const Settings& other) const;
    };

    /// The tab of @p document's analysis with the General tab's @p parameters, @p calculator and
    /// @p rocket (the document's), started from @p initialSettings (nullopt: the defaults) and
    /// @p ranges, asking its questions through @p services; all must outlive it.
    ComponentAnalysisPlotExportPanel(OpenRocketDocument& document, CAParameters& parameters,
                                     AerodynamicCalculator& calculator, Rocket& rocket,
                                     const GuiServices&             services,
                                     const std::optional<Settings>& initialSettings,
                                     const Ranges& ranges, QWidget* parent);
    ~ComponentAnalysisPlotExportPanel() override;
    ComponentAnalysisPlotExportPanel(const ComponentAnalysisPlotExportPanel&)            = delete;
    ComponentAnalysisPlotExportPanel& operator=(const ComponentAnalysisPlotExportPanel&) = delete;
    ComponentAnalysisPlotExportPanel(ComponentAnalysisPlotExportPanel&&)                 = delete;
    ComponentAnalysisPlotExportPanel& operator=(ComponentAnalysisPlotExportPanel&&)      = delete;

    /// The design analysed (getDocument()).
    [[nodiscard]] OpenRocketDocument& document() const noexcept { return *m_document; }
    /// The domain parameter selected (getSelectedParameter()).
    [[nodiscard]] const CADomainDataType& selectedParameter() const;
    /// The General tab's parameters (getParameters()).
    [[nodiscard]] const CAParameters& parameters() const noexcept { return *m_parameters; }
    [[nodiscard]] const GuiServices&  services() const noexcept { return m_services; }
    /// The components' choices of both inner tabs.
    [[nodiscard]] const CAComponentChooser& chooser() const noexcept { return m_chooser; }
    [[nodiscard]] CAComponentChooser&       chooser() noexcept { return m_chooser; }
    /// The data types offered (getValidTypes()).
    [[nodiscard]] const std::vector<const CADataType*>& types() const noexcept { return m_types; }

    /// The sweep (runParameterSweep(), see the class comment): its data, or nullopt after its Error
    /// was shown.
    [[nodiscard]] std::optional<CADataBranch> runParameterSweep();

    /// The plot (CAPlotPanel.doPlot()): the sweep, then the plot of the plot tab's configuration
    /// (its components retained first: bug 132) in a CAPlotDialog over the dialog
    /// (CAPlotDialog::showPlot()). Nothing after an Error.
    void doPlot();
    /// The export (CAExportPanel::doExport()).
    bool doExport();
    /// The OK button's action: doPlot() or doExport() after the inner tab; the spinners' pending
    /// edits committed first.
    void ok();

    /// The settings now (getSettings() without its storing).
    [[nodiscard]] Settings settings() const;
    /// The ranges now.
    [[nodiscard]] Ranges ranges() const;
    /// What Java's getSettings() stores when the dialog closes: the export's CSV options and ticks.
    void storePreferences() const;

    /// The widgets.
    [[nodiscard]] QComboBox&     parameterSelector() const noexcept { return *m_parameterSelector; }
    [[nodiscard]] UnitSpinBox&   minSpinner() const noexcept { return *m_minSpinner; }
    [[nodiscard]] UnitSpinBox&   maxSpinner() const noexcept { return *m_maxSpinner; }
    [[nodiscard]] UnitSpinBox&   deltaSpinner() const noexcept { return *m_deltaSpinner; }
    [[nodiscard]] UnitSelector&  minUnitSelector() const noexcept { return *m_minUnitSelector; }
    [[nodiscard]] UnitSelector&  maxUnitSelector() const noexcept { return *m_maxUnitSelector; }
    [[nodiscard]] UnitSelector&  deltaUnitSelector() const noexcept { return *m_deltaUnitSelector; }
    [[nodiscard]] QTabWidget&    tabs() const noexcept { return *m_tabs; }
    [[nodiscard]] CAPlotPanel&   plotTab() const noexcept { return *m_plotTab; }
    [[nodiscard]] CAExportPanel& exportTab() const noexcept { return *m_exportTab; }
    /// The OK button (getOkButton()): the dialog takes it into its button row.
    [[nodiscard]] QPushButton& okButton() const noexcept { return *m_okButton; }

    /// The bindings the spinners show now: the selected parameter's range.
    [[nodiscard]] const std::shared_ptr<DoubleBinding>& minBinding() const;
    [[nodiscard]] const std::shared_ptr<DoubleBinding>& maxBinding() const;
    [[nodiscard]] const std::shared_ptr<DoubleBinding>& deltaBinding() const;

private:
    /// One domain parameter's range and its spinners' bindings (Java's minModel, maxModel and
    /// deltaModel over the static type).
    struct RangeEditing
    {
        explicit RangeEditing(const CADomainRange& start) : range(start) { }

        CADomainRange range;
        /// The range's signal (ObjectSelection: the bindings follow it); never emitted by the
        /// range itself, whose setters the selection's apply() follows.
        Signal<>                       changed;
        std::shared_ptr<DoubleBinding> min;
        std::shared_ptr<DoubleBinding> max;
        std::shared_ptr<DoubleBinding> delta;
    };

    /// The "X axis configuration" box (addTopPanel()), added to @p layout.
    void addTopPanel(QVBoxLayout& layout, const std::optional<Settings>& initialSettings);
    /// The inner tabs "Plot" and "Export" (the constructor's "Tabbed pane"), added to @p layout.
    void addTabbedPane(QVBoxLayout& layout, const std::optional<Settings>& initialSettings);
    /// The bindings of every parameter's range.
    void makeRangeBindings();
    /// The editing of @p type's range.
    [[nodiscard]] RangeEditing& editingOf(const CADomainDataType& type) const;
    /// Java's updateModels() and the spinners' new models: the selected parameter's range shown,
    /// its units the default ones.
    void showSelectedRange();
    /// The parameter selector's action (Java's ActionListener): the range shown, the plot's domain.
    void parameterSelected();
    /// The plot configuration changed (onPlotConfigurationChanged()): its domain selected.
    void plotConfigurationChanged();
    /// The OK button's text after the inner tab.
    void updateOkButton();

    OpenRocketDocument*            m_document;
    CAParameters*                  m_parameters;
    Rocket*                        m_rocket;
    GuiServices                    m_services;
    CAParameterSweep               m_sweep;
    CAComponentChooser             m_chooser;
    std::vector<const CADataType*> m_types;
    /// The ranges and their bindings, then the scope of the bindings (released first).
    std::vector<std::unique_ptr<RangeEditing>> m_ranges;
    BindingScope                               m_scope;

    QComboBox*     m_parameterSelector{nullptr};
    UnitSpinBox*   m_minSpinner{nullptr};
    UnitSpinBox*   m_maxSpinner{nullptr};
    UnitSpinBox*   m_deltaSpinner{nullptr};
    UnitSelector*  m_minUnitSelector{nullptr};
    UnitSelector*  m_maxUnitSelector{nullptr};
    UnitSelector*  m_deltaUnitSelector{nullptr};
    QTabWidget*    m_tabs{nullptr};
    CAPlotPanel*   m_plotTab{nullptr};
    CAExportPanel* m_exportTab{nullptr};
    QPushButton*   m_okButton{nullptr};
};

}  // namespace QtRocket::Gui

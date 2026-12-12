#pragma once

#include <memory>
#include <optional>

#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QWidget>
#include <QtContainerFwd>

#include "QtRocket/aero/FlightConditions.h"
#include "QtRocket/componentanalysis/CAParameters.h"
#include "QtRocket/componentanalysis/ComponentAnalysisTables.h"
#include "QtRocket/gui/widgets/BindingScope.h"
#include "QtRocket/util/Uuid.h"

class QListWidget;
class QPushButton;
class QTabWidget;
class QTableView;

namespace QtRocket
{
class AerodynamicCalculator;
class Rocket;
class Unit;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class ComponentAnalysisTableModel;
class ConfigurationComboBox;
class DesignPhysics;
class DoubleBinding;
class GuiServices;
class RocketPanel;
class StageSelector;
class UnitSelector;

/// The General tab of the component analysis dialog (OpenRocket's ComponentAnalysisGeneralPanel,
/// swing gui/dialogs/componentanalysis/): the conditions of the analysis, its warnings and the
/// tables of its components (Stability, Drag characteristics, Roll dynamics) for one design
/// window's design, its design view and its selection.
///
/// The conditions (parameters(): CAParameters over the design's rocket, theta the design view's
/// rotation when the tab is made (RocketFigure::rotation()), an angle of attack and a roll rate of
/// 0, the preferences' default Mach number), each a row of a label, a spin box, a unit selector
/// and a slider (ConfigFields' number row; objectName the Java property) over a DoubleBinding of
/// an ObjectSelection of the parameters:
/// - "Wind direction:" ("Theta"): 0 to 2 pi, the slider 0 to 2 pi, with the toggle "Worst"
///   ("worstToggle", on) beside the slider;
/// - "Angle of attack:" ("AOA"): 0 to pi, the slider 0 to pi;
/// - "Mach number:" ("Mach"): 0 to 6 (a coefficient), the slider 0 to 3;
/// - "Roll rate:" ("RollRate"): unbounded, the slider -40 pi to 40 pi rad/s.
/// A unit chosen in a unit selector is the parameters' unit of that parameter
/// (CAParameters::setThetaUnit() ...; set once when the tab is made too), which the export's
/// header shows.
///
/// Worst: while it is on, each computation takes the worst wind direction
/// (ComponentAnalysisTables::compute()'s worstTheta()) and sets it on the wind direction's
/// binding (clamped to [0, 2 pi]) without turning Worst off: Java's fakeChange. Any other change
/// the wind direction's binding tells of (the user's value through the spin box or the slider,
/// its unit) turns Worst off, as Java's slider listener does. A click on the toggle computes again.
///
/// The computation (Java's stateChanged()): ComponentAnalysisTables::compute() of the rocket's
/// selected configuration with the tab's own calculator (a new BarrowmanCalculator: Java's
/// rocketPanel.getAerodynamicCalculator().newInstance()), the parameters, Worst and the tab's
/// FlightConditions (made for the selected configuration when the tab is made: the reference
/// length and area labels show them), then the tables (ComponentAnalysisTableModel), and the
/// warnings list ("Warnings:", "warningList": each warning's text, or "No warnings." in grey
/// italics). It runs once when the tab is made, then once per pass of the event loop after any
/// change of the rocket (its change events: a stage toggled in "Active stages:", a configuration
/// chosen in "Motor configuration:", an edit, an undo), of a parameter or of Worst, however many
/// came (Java computes at every event); tablesComputed() tells of each.
///
/// The design view (Java: the parameters' listener RocketPanel.onThetaChanged() ...): every
/// change of a parameter is set on the window's DesignPhysics (setCPTheta(), setCPAOA(),
/// setCPMach(), setCPRoll(): the figure turns to the wind direction, and the CP and the overlay's
/// "at M=" line follow), the change of a retained setting when the tab is made excepted. These
/// conditions stay in the design view after the dialog closes, as in OpenRocket
/// (ComponentAnalysisGeneralPanel.java:546: deliberately, so that reopening starts from the same
/// state).
///
/// The tables (QTableViews "stabilityTable", "dragTable" and "rollTable" in the tabs
/// "analysisTabbedPane": Stability, Drag characteristics, Roll dynamics, with their tool tips):
/// ComponentAnalysisTableModel's rows drawn by a ComponentAnalysisTableDelegate under a
/// RichTextHeaderView, several rows selectable. The first selected row's component is selected
/// in the window (its RocketPanel's DocumentSelectionModel, by id), a motor's row and no row
/// clear the window's selection (CAListSelectionListener with RocketPanel.setSelectedComponent()),
/// whenever the user changes the selection. A computation clears every table's selection and
/// current row, and, when a table had selected rows, the window's selection too (Java's
/// fireTableDataChanged(): JTable.tableChanged() clears the table's selection, and
/// CAListSelectionListener then selects getComponentForRow(-1), null, in the window).
///
/// Below: "Reference length:" and "Reference area:" (labels a point smaller), each the
/// conditions' value in its unit (UnitSelector's VALUE display, a point smaller).
///
/// stop() is the dialog's close (Java's windowClosed listener): the settings are kept
/// (settings()), the listeners of the rocket and the parameters go, the bindings drop every write
/// from then on, and nothing is computed any more; the design view keeps the conditions.
///
/// The document's rocket must outlive the tab; the design view may go first (nothing is set on it
/// then, and the window's selection is left alone).
///
/// Deviations from OpenRocket:
/// - The computation is coalesced: once per pass of the event loop (Java: at every change event
///   of the rocket and every change of a model; a slider drag computes once per pass here).
/// - A computation's worst wind direction is set on the parameters and the tables are those of
///   that direction at once (ComponentAnalysisTables); Java sets it and computes again (the same
///   tables).
/// - Worst is turned off when the wind direction's binding changes its value or unit; Java's slider
///   listener hears every setValue(), also of the value it has (a typed number equal to the shown
///   one).
/// - A computation clears the window's selection when a table had selected rows; Java's also when
///   a table had only a lead row left (a Ctrl+click that unselected its last selected row, after
///   which the user selected a component in the window).
/// - The Component column keeps its default width (200 pixels in Stability and Drag
///   characteristics), the other columns share the rest equally; Java's JTable shares the width in
///   proportion to the default widths (200 and 100; 75 each in Roll dynamics).
/// - OpenRocket bug 135 (ComponentAnalysisTables): a stage selection the force analysis cannot
///   handle shows the masses and CGs, empty CP and CNa cells, no drag or roll rows and the reason
///   among the warnings; Java's panel dies of a NullPointerException.
class ComponentAnalysisGeneralPanel final : public QWidget
{
    Q_OBJECT

public:
    /// What the tab keeps for the next dialog of the same design (Java's Settings, which the
    /// dialog's DialogSettings holds: ComponentAnalysisDialog::Settings).
    struct Settings
    {
        /// The parameters' values (rad, rad, -, rad/s).
        double theta{0.0};
        double aoa{0.0};
        double mach{0.0};
        double rollRate{0.0};
        /// The units of the four rows (units of the core's process-wide unit groups); null keeps
        /// the default unit.
        const Unit* thetaUnit{nullptr};
        const Unit* aoaUnit{nullptr};
        const Unit* machUnit{nullptr};
        const Unit* rollRateUnit{nullptr};
        /// Whether Worst is on.
        bool worstSelected{true};
        /// The selected table's tab.
        int selectedTab{0};

        [[nodiscard]] bool operator==(const Settings& other) const = default;
    };

    /// The tab of @p rocketPanel's design (its document's rocket), its parameters' units and
    /// Worst those of @p initialSettings when given (Java: null for a dialog of another design),
    /// the default Mach number of @p services' preferences (which, with the services, must
    /// outlive the tab). Computes the tables at once.
    ComponentAnalysisGeneralPanel(RocketPanel& rocketPanel, const GuiServices& services,
                                  const std::optional<Settings>& initialSettings,
                                  QWidget*                       parent = nullptr);
    ~ComponentAnalysisGeneralPanel() override;
    ComponentAnalysisGeneralPanel(const ComponentAnalysisGeneralPanel&)            = delete;
    ComponentAnalysisGeneralPanel& operator=(const ComponentAnalysisGeneralPanel&) = delete;
    ComponentAnalysisGeneralPanel(ComponentAnalysisGeneralPanel&&)                 = delete;
    ComponentAnalysisGeneralPanel& operator=(ComponentAnalysisGeneralPanel&&)      = delete;

    /// The analysis' conditions (getParameters()): the Plot / Export tab sweeps a copy of them
    /// (CAParameterSweep) and writes them into the export.
    [[nodiscard]] CAParameters&       parameters() noexcept { return m_parameters; }
    [[nodiscard]] const CAParameters& parameters() const noexcept { return m_parameters; }
    /// The tab's calculator (getAerodynamicCalculator()), which the Plot / Export tab's sweeps use.
    [[nodiscard]] AerodynamicCalculator& aerodynamicCalculator() const noexcept
    {
        return *m_calculator;
    }
    /// The design's rocket (getRocket()).
    [[nodiscard]] Rocket& rocket() const noexcept { return *m_rocket; }
    /// The conditions of the last computation, the reference length and area included.
    [[nodiscard]] const FlightConditions& conditions() const noexcept { return m_conditions; }
    /// The tables of the last computation.
    [[nodiscard]] const ComponentAnalysisTables& tables() const noexcept { return m_tables; }

    /// The settings to keep (getSettings()): those of stop() once it was called, else those now.
    [[nodiscard]] Settings settings() const;

    /// Ends the tab (see the class comment). Nothing the second time.
    void stop();
    /// Whether stop() ended the tab.
    [[nodiscard]] bool isStopped() const noexcept { return m_stopped; }

    /// The bindings of the four rows: the wind direction, the angle of attack, the Mach number,
    /// the roll rate.
    [[nodiscard]] const std::shared_ptr<DoubleBinding>& thetaBinding() const noexcept
    {
        return m_theta;
    }
    [[nodiscard]] const std::shared_ptr<DoubleBinding>& aoaBinding() const noexcept
    {
        return m_aoa;
    }
    [[nodiscard]] const std::shared_ptr<DoubleBinding>& machBinding() const noexcept
    {
        return m_mach;
    }
    [[nodiscard]] const std::shared_ptr<DoubleBinding>& rollRateBinding() const noexcept
    {
        return m_roll;
    }

    [[nodiscard]] QPushButton&           worstToggle() const noexcept { return *m_worstToggle; }
    [[nodiscard]] QListWidget&           warningList() const noexcept { return *m_warningList; }
    [[nodiscard]] StageSelector&         stageSelector() const noexcept { return *m_stages; }
    [[nodiscard]] ConfigurationComboBox& configurationComboBox() const noexcept
    {
        return *m_configurations;
    }
    [[nodiscard]] QTabWidget& analysisTabs() const noexcept { return *m_analysisTabs; }
    [[nodiscard]] QTableView& stabilityTable() const noexcept { return *m_stabilityTable; }
    [[nodiscard]] QTableView& dragTable() const noexcept { return *m_dragTable; }
    [[nodiscard]] QTableView& rollTable() const noexcept { return *m_rollTable; }
    [[nodiscard]] ComponentAnalysisTableModel& stabilityModel() const noexcept
    {
        return *m_stabilityModel;
    }
    [[nodiscard]] ComponentAnalysisTableModel& dragModel() const noexcept { return *m_dragModel; }
    [[nodiscard]] ComponentAnalysisTableModel& rollModel() const noexcept { return *m_rollModel; }
    /// "Reference length:" and "Reference area:"'s values.
    [[nodiscard]] UnitSelector& referenceLengthSelector() const noexcept
    {
        return *m_referenceLength;
    }
    [[nodiscard]] UnitSelector& referenceAreaSelector() const noexcept { return *m_referenceArea; }

    /// The texts of the warnings list ("No warnings." alone when there is none).
    [[nodiscard]] QStringList warningTexts() const;

Q_SIGNALS:
    /// A computation ended: tables(), the tables' models and the warnings are those of now.
    void tablesComputed();

private:
    /// The four rows, the Worst toggle and the warnings list.
    void buildConditions();
    /// "Active stages:" and "Motor configuration:".
    void buildSelectors();
    /// The tabs of the three tables.
    void buildTables();
    /// "Reference length:" and "Reference area:".
    void buildReferences();
    /// A table of @p model in the tabs.
    [[nodiscard]] QTableView* makeTable(ComponentAnalysisTableModel& model, const QString& name);
    /// Connects the parameters to the design view, the rocket and the parameters to the
    /// computation, and the wind direction to Worst.
    void connectChanges();
    /// Applies @p settings' units to the bindings.
    void applyUnits(const Settings& settings) const;

    /// Asks for a computation in the next pass of the event loop (one however often asked).
    void scheduleComputation();
    /// The computation (see the class comment); nothing once stopped.
    void compute();
    /// Shows m_tables in the models and the warnings list.
    void showTables();
    /// The user's selection in @p table of @p model: its first row's component selected in the
    /// window.
    void tableSelectionChanged(const QTableView& table, const ComponentAnalysisTableModel& model);
    /// Selects the component with the id @p id alone in the window, or nothing for nullopt and a
    /// component that is not there (RocketPanel.setSelectedComponent()); nothing without the
    /// window's design view or selection.
    void selectInWindow(const std::optional<Uuid>& id) const;
    /// The settings now (captureSettings()).
    [[nodiscard]] Settings captureSettings() const;

    QPointer<RocketPanel>                  m_rocketPanel;
    QPointer<DesignPhysics>                m_physics;
    Rocket*                                m_rocket;
    const GuiServices*                     m_services;
    std::unique_ptr<AerodynamicCalculator> m_calculator;
    FlightConditions                       m_conditions;
    CAParameters                           m_parameters;
    /// The bindings and the connections, released by stop() (declared after the objects they
    /// refer to: destroyed first).
    BindingScope                   m_scope;
    std::shared_ptr<DoubleBinding> m_theta;
    std::shared_ptr<DoubleBinding> m_aoa;
    std::shared_ptr<DoubleBinding> m_mach;
    std::shared_ptr<DoubleBinding> m_roll;

    QPushButton*                 m_worstToggle{nullptr};
    QListWidget*                 m_warningList{nullptr};
    StageSelector*               m_stages{nullptr};
    ConfigurationComboBox*       m_configurations{nullptr};
    QTabWidget*                  m_analysisTabs{nullptr};
    ComponentAnalysisTableModel* m_stabilityModel{nullptr};
    ComponentAnalysisTableModel* m_dragModel{nullptr};
    ComponentAnalysisTableModel* m_rollModel{nullptr};
    QTableView*                  m_stabilityTable{nullptr};
    QTableView*                  m_dragTable{nullptr};
    QTableView*                  m_rollTable{nullptr};
    UnitSelector*                m_referenceLength{nullptr};
    UnitSelector*                m_referenceArea{nullptr};

    ComponentAnalysisTables m_tables;
    std::optional<Settings> m_closedSettings;
    /// Java's fakeChange: the computation sets the worst wind direction.
    bool m_fakeChange{false};
    bool m_computationPending{false};
    /// The models are being given new rows (their selection changes tell the window nothing).
    bool m_updatingTables{false};
    bool m_stopped{false};
};

}  // namespace QtRocket::Gui

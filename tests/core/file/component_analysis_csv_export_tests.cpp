// Tests of CsvExport's component analysis overload. OpenRocket has no test of its CSVExport; the
// texts expected here are what OpenRocket's CSVExport.exportCSV() of component analysis data
// writes for the same branches, parameters, choices and options: the transcript of
// tools/openrocket-probes/component-analysis-csv (ComponentAnalysisCsvProbe; its CASE lines, each
// constant below named after one), run on OpenRocket's core with its test services, over
// TestRockets' makeEstesAlphaIII() and makeBeta() and the example "A simple model rocket".

#include <array>
#include <cstddef>
#include <filesystem>
#include <format>
#include <ios>
#include <limits>
#include <memory>
#include <numbers>
#include <ostream>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/aero/BarrowmanCalculator.h"
#include "QtRocket/componentanalysis/CADataBranch.h"
#include "QtRocket/componentanalysis/CADataType.h"
#include "QtRocket/componentanalysis/CADomainDataType.h"
#include "QtRocket/componentanalysis/CAParameterSweep.h"
#include "QtRocket/componentanalysis/CAParameters.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/CsvExport.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/LaunchLug.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/TrapezoidFinSet.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "QtRocket/util/Uuid.h"
#include "TestTempDir.h"
#include "file/LimitedBuffer.h"
#include "goldens/GoldenExamples.h"
#include "rocket/TestRockets.h"
#include "simulation/SimulationTestSupport.h"
#include "unit/DefaultUnitsGuard.h"

namespace QtRocket::Test
{
namespace
{

// ===================================================================== OpenRocket's texts

/// ComponentAnalysisCsvProbe, CASE defaults
constexpr std::string_view kDefaults =
    "# Parameters:,Wind direction:,0.10471975511965977,Angle of attack:,0.0,Roll rate:,0.0,"
    "Active stages:,Stage,Flight configuration:,[No motors]\n"
    "# 4 data points written for 6 variables.\n"
    "# Mach number,CP (Estes Alpha III / Code Verification Rocket) (cm),CP (3 Fin Set) (cm),"
    "CN\xCE\xB1 (Estes Alpha III / Code Verification Rocket) (\xE2\x80\x8B),CN\xCE\xB1 (Nose "
    "Cone) (\xE2\x80\x8B),Total CD (Estes Alpha III / Code Verification Rocket) (\xE2\x80\x8B),"
    "Total CD (Body Tube) (\xE2\x80\x8B)\n"
    "0,33.056,37.46,14.903,NaN,0.638,0.434\n"
    "1.234e-4,0.04,150,0,NaN,-0.001,0.5\n"
    "0.35,NaN,0,1e-7,2,Inf,0\n"
    "1.235e4,-25,1250,1.235e5,0.5,2,0\n";

/// ComponentAnalysisCsvProbe, CASE aoa-domain-units
constexpr std::string_view kAoaDomainUnits =
    "# Parameters:,Wind direction:,6\xC2\xB0,Mach:,0.300 \xE2\x80\x8B,Roll rate:,0 rpm,Active "
    "stages:,Stage,Flight configuration:,[No motors]\n"
    "# 4 data points written for 6 variables.\n"
    "# Angle of attack,CP (Estes Alpha III / Code Verification Rocket) (mm),CP (3 Fin Set) (mm),"
    "CN\xCE\xB1 (Estes Alpha III / Code Verification Rocket) (\xE2\x80\x8B),CN\xCE\xB1 (Nose "
    "Cone) (\xE2\x80\x8B),Total CD (Estes Alpha III / Code Verification Rocket) (\xE2\x80\x8B),"
    "Total CD (Body Tube) (\xE2\x80\x8B)\n"
    "0,330.558,374.6,14.903,NaN,0.638,0.434\n"
    "1.234e-4,0.4,1500,0,NaN,-0.001,0.5\n"
    "0.35,NaN,0,1e-7,2,Inf,0\n"
    "1.235e4,-250,1.25e4,1.235e5,0.5,2,0\n";

/// ComponentAnalysisCsvProbe, CASE wind-domain-units
constexpr std::string_view kWindDomainUnits =
    "# Parameters:,Angle of attack:,0.09 rad,Mach:,0.3,Roll rate:,57.3 \xC2\xB0/s,Active "
    "stages:,Stage,Flight configuration:,[No motors]\n"
    "# 4 data points written for 2 variables.\n"
    "# Wind direction,CP (3 Fin Set) (in),Total Cl (3 Fin Set) (\xE2\x80\x8B)\n"
    "0,14.748,-0.128\n"
    "1.234e-4,59.055,0\n"
    "0.35,0,0\n"
    "1.235e4,492.126,3e-5\n";

/// ComponentAnalysisCsvProbe, CASE roll-domain-units
constexpr std::string_view kRollDomainUnits =
    "# Parameters:,Wind direction:,360 arcmin,Angle of attack:,0\xC2\xB0,Mach:,0.300 "
    "\xE2\x80\x8B,Active stages:,Stage,Flight configuration:,[No motors]\n"
    "# 4 data points written for 1 variables.\n"
    "# Roll rate,CN\xCE\xB1 (Estes Alpha III / Code Verification Rocket) (\xE2\x80\x8B)\n"
    "0,14.903\n"
    "1.234e-4,0\n"
    "0.35,1e-7\n"
    "1.235e4,1.235e5\n";

/// ComponentAnalysisCsvProbe, CASE separator-semicolon
constexpr std::string_view kSeparatorSemicolon =
    "% Parameters:;Wind direction:;0.10471975511965977;Angle of attack:;0.0;Roll "
    "rate:;0.0;Active stages:;Stage;Flight configuration:;[No motors]\n"
    "% 4 data points written for 6 variables.\n"
    "% Mach number;CP (Estes Alpha III / Code Verification Rocket) (cm);CP (3 Fin Set) "
    "(cm);CN\xCE\xB1 (Estes Alpha III / Code Verification Rocket) (\xE2\x80\x8B);CN\xCE\xB1 "
    "(Nose Cone) (\xE2\x80\x8B);Total CD (Estes Alpha III / Code Verification Rocket) "
    "(\xE2\x80\x8B);Total CD (Body Tube) (\xE2\x80\x8B)\n"
    "0;33.056;37.46;14.903;NaN;0.638;0.434\n"
    "1.234e-4;0.04;150;0;NaN;-0.001;0.5\n"
    "0.35;NaN;0;1e-7;2;Inf;0\n"
    "1.235e4;-25;1250;1.235e5;0.5;2;0\n";

/// ComponentAnalysisCsvProbe, CASE separator-space
constexpr std::string_view kSeparatorSpace =
    "; Parameters: Wind direction: 0.10471975511965977 Angle of attack: 0.0 Roll rate: 0.0 "
    "Active stages: Stage Flight configuration: [No motors]\n"
    "; 4 data points written for 6 variables.\n"
    "; Mach number CP (Estes Alpha III / Code Verification Rocket) (cm) CP (3 Fin Set) (cm) "
    "CN\xCE\xB1 (Estes Alpha III / Code Verification Rocket) (\xE2\x80\x8B) CN\xCE\xB1 (Nose "
    "Cone) (\xE2\x80\x8B) Total CD (Estes Alpha III / Code Verification Rocket) (\xE2\x80\x8B) "
    "Total CD (Body Tube) (\xE2\x80\x8B)\n"
    "0 33.056 37.46 14.903 NaN 0.638 0.434\n"
    "1.234e-4 0.04 150 0 NaN -0.001 0.5\n"
    "0.35 NaN 0 1e-7 2 Inf 0\n"
    "1.235e4 -25 1250 1.235e5 0.5 2 0\n";

/// ComponentAnalysisCsvProbe, CASE separator-tab
constexpr std::string_view kSeparatorTab =
    "// Parameters:\tWind direction:\t0.10471975511965977\tAngle of attack:\t0.0\tRoll "
    "rate:\t0.0\tActive stages:\tStage\tFlight configuration:\t[No motors]\n"
    "// 4 data points written for 6 variables.\n"
    "// Mach number\tCP (Estes Alpha III / Code Verification Rocket) (cm)\tCP (3 Fin Set) "
    "(cm)\tCN\xCE\xB1 (Estes Alpha III / Code Verification Rocket) (\xE2\x80\x8B)\tCN\xCE\xB1 "
    "(Nose Cone) (\xE2\x80\x8B)\tTotal CD (Estes Alpha III / Code Verification Rocket) "
    "(\xE2\x80\x8B)\tTotal CD (Body Tube) (\xE2\x80\x8B)\n"
    "0\t33.056\t37.46\t14.903\tNaN\t0.638\t0.434\n"
    "1.234e-4\t0.04\t150\t0\tNaN\t-0.001\t0.5\n"
    "0.35\tNaN\t0\t1e-7\t2\tInf\t0\n"
    "1.235e4\t-25\t1250\t1.235e5\t0.5\t2\t0\n";

/// ComponentAnalysisCsvProbe, CASE decimals-0-plain
constexpr std::string_view kDecimals0Plain =
    "# Parameters:,Wind direction:,0.10471975511965977,Angle of attack:,0.0,Roll rate:,0.0,"
    "Active stages:,Stage,Flight configuration:,[No motors]\n"
    "# 4 data points written for 6 variables.\n"
    "# Mach number,CP (Estes Alpha III / Code Verification Rocket) (cm),CP (3 Fin Set) (cm),"
    "CN\xCE\xB1 (Estes Alpha III / Code Verification Rocket) (\xE2\x80\x8B),CN\xCE\xB1 (Nose "
    "Cone) (\xE2\x80\x8B),Total CD (Estes Alpha III / Code Verification Rocket) (\xE2\x80\x8B),"
    "Total CD (Body Tube) (\xE2\x80\x8B)\n"
    "0,33,37,15,NaN,1,0\n"
    "0,0,150,0,NaN,-0,1\n"
    "0,NaN,0,0,2,Inf,0\n"
    "12346,-25,1250,123456,1,2,0\n";

/// ComponentAnalysisCsvProbe, CASE decimals-1-exponential
constexpr std::string_view kDecimals1Exponential =
    "# Parameters:,Wind direction:,0.10471975511965977,Angle of attack:,0.0,Roll rate:,0.0,"
    "Active stages:,Stage,Flight configuration:,[No motors]\n"
    "# 4 data points written for 6 variables.\n"
    "# Mach number,CP (Estes Alpha III / Code Verification Rocket) (cm),CP (3 Fin Set) (cm),"
    "CN\xCE\xB1 (Estes Alpha III / Code Verification Rocket) (\xE2\x80\x8B),CN\xCE\xB1 (Nose "
    "Cone) (\xE2\x80\x8B),Total CD (Estes Alpha III / Code Verification Rocket) (\xE2\x80\x8B),"
    "Total CD (Body Tube) (\xE2\x80\x8B)\n"
    "0,33.1,37.5,14.9,NaN,0.6,0.4\n"
    "1.2e-4,0,150,0,NaN,-0,0.5\n"
    "0.4,NaN,0,1e-7,2,Inf,0\n"
    "1.2e4,-25,1250,1.2e5,0.5,2,0\n";

/// ComponentAnalysisCsvProbe, CASE decimals-8-exponential
constexpr std::string_view kDecimals8Exponential =
    "# Parameters:,Wind direction:,0.10471975511965977,Angle of attack:,0.0,Roll rate:,0.0,"
    "Active stages:,Stage,Flight configuration:,[No motors]\n"
    "# 4 data points written for 6 variables.\n"
    "# Mach number,CP (Estes Alpha III / Code Verification Rocket) (cm),CP (3 Fin Set) (cm),"
    "CN\xCE\xB1 (Estes Alpha III / Code Verification Rocket) (\xE2\x80\x8B),CN\xCE\xB1 (Nose "
    "Cone) (\xE2\x80\x8B),Total CD (Estes Alpha III / Code Verification Rocket) (\xE2\x80\x8B),"
    "Total CD (Body Tube) (\xE2\x80\x8B)\n"
    "0,33.0558027,37.46,14.90257702,NaN,0.63764822,0.43446\n"
    "1.234e-4,0.04,150,0,NaN,-0.0012,0.5\n"
    "0.35,NaN,0,1e-7,2,Inf,0\n"
    "1.2345678e4,-25,1250,1.23456e5,0.5,2,0\n";

/// ComponentAnalysisCsvProbe, CASE decimals-15-plain
constexpr std::string_view kDecimals15Plain =
    "# Parameters:,Wind direction:,0.10471975511965977,Angle of attack:,0.0,Roll rate:,0.0,"
    "Active stages:,Stage,Flight configuration:,[No motors]\n"
    "# 4 data points written for 6 variables.\n"
    "# Mach number,CP (Estes Alpha III / Code Verification Rocket) (cm),CP (3 Fin Set) (cm),"
    "CN\xCE\xB1 (Estes Alpha III / Code Verification Rocket) (\xE2\x80\x8B),CN\xCE\xB1 (Nose "
    "Cone) (\xE2\x80\x8B),Total CD (Estes Alpha III / Code Verification Rocket) (\xE2\x80\x8B),"
    "Total CD (Body Tube) (\xE2\x80\x8B)\n"
    "0,33.055802703513606,37.45999999999999,14.902577021149774,NaN,0.637648220859729,0.43446\n"
    "0.0001234,0.04,150,0,NaN,-0.0012,0.5\n"
    "0.35,NaN,0,0.0000001,2,Inf,0\n"
    "12345.678,-25,1250,123456,0.5,2,0\n";

/// ComponentAnalysisCsvProbe, CASE no-analysis-comments
constexpr std::string_view kNoAnalysisComments =
    "# Mach number,CP (Estes Alpha III / Code Verification Rocket) (cm),CP (3 Fin Set) (cm),"
    "CN\xCE\xB1 (Estes Alpha III / Code Verification Rocket) (\xE2\x80\x8B),CN\xCE\xB1 (Nose "
    "Cone) (\xE2\x80\x8B),Total CD (Estes Alpha III / Code Verification Rocket) (\xE2\x80\x8B),"
    "Total CD (Body Tube) (\xE2\x80\x8B)\n"
    "0,33.056,37.46,14.903,NaN,0.638,0.434\n"
    "1.234e-4,0.04,150,0,NaN,-0.001,0.5\n"
    "0.35,NaN,0,1e-7,2,Inf,0\n"
    "1.235e4,-25,1250,1.235e5,0.5,2,0\n";

/// ComponentAnalysisCsvProbe, CASE no-field-descriptions
constexpr std::string_view kNoFieldDescriptions =
    "# Parameters:,Wind direction:,0.10471975511965977,Angle of attack:,0.0,Roll rate:,0.0,"
    "Active stages:,Stage,Flight configuration:,[No motors]\n"
    "# 4 data points written for 6 variables.\n"
    "0,33.056,37.46,14.903,NaN,0.638,0.434\n"
    "1.234e-4,0.04,150,0,NaN,-0.001,0.5\n"
    "0.35,NaN,0,1e-7,2,Inf,0\n"
    "1.235e4,-25,1250,1.235e5,0.5,2,0\n";

/// ComponentAnalysisCsvProbe, CASE no-comments
constexpr std::string_view kNoComments =
    "0,33.056,37.46,14.903,NaN,0.638,0.434\n"
    "1.234e-4,0.04,150,0,NaN,-0.001,0.5\n"
    "0.35,NaN,0,1e-7,2,Inf,0\n"
    "1.235e4,-25,1250,1.235e5,0.5,2,0\n";

/// ComponentAnalysisCsvProbe, CASE empty-middle
constexpr std::string_view kEmptyMiddle =
    "# Parameters:,Wind direction:,0.10471975511965977,Angle of attack:,0.0,Roll rate:,0.0,"
    "Active stages:,Stage,Flight configuration:,[No motors]\n"
    "# 4 data points written for 2 variables.\n"
    "# Mach number,CP (Estes Alpha III / Code Verification Rocket) (cm),Total CD (Estes Alpha "
    "III / Code Verification Rocket) (\xE2\x80\x8B)\n"
    "0,33.056,0.638\n"
    "1.234e-4,0.04,-0.001\n"
    "0.35,NaN,Inf\n"
    "1.235e4,-25,2\n";

/// ComponentAnalysisCsvProbe, CASE empty-last
constexpr std::string_view kEmptyLast =
    "# Parameters:,Wind direction:,0.10471975511965977,Angle of attack:,0.0,Roll rate:,0.0,"
    "Active stages:,Stage,Flight configuration:,[No motors]\n"
    "# 4 data points written for 2 variables.\n"
    "# Mach number,CP (Estes Alpha III / Code Verification Rocket) (cm),CN\xCE\xB1 (Estes Alpha "
    "III / Code Verification Rocket) (\xE2\x80\x8B),\n"
    "0,33.056,14.903\n"
    "1.234e-4,0.04,0\n"
    "0.35,NaN,1e-7\n"
    "1.235e4,-25,1.235e5\n";

/// ComponentAnalysisCsvProbe, CASE empty-only
constexpr std::string_view kEmptyOnly =
    "# Parameters:,Wind direction:,0.10471975511965977,Angle of attack:,0.0,Roll rate:,0.0,"
    "Active stages:,Stage,Flight configuration:,[No motors]\n"
    "# 4 data points written for 0 variables.\n"
    "# Mach number,\n"
    "0,\n"
    "1.234e-4,\n"
    "0.35,\n"
    "1.235e4,\n";

/// ComponentAnalysisCsvProbe, CASE no-fields
constexpr std::string_view kNoFields =
    "# Parameters:,Wind direction:,0.10471975511965977,Angle of attack:,0.0,Roll rate:,0.0,"
    "Active stages:,Stage,Flight configuration:,[No motors]\n"
    "# 4 data points written for 0 variables.\n"
    "# Mach number,\n"
    "0,\n"
    "1.234e-4,\n"
    "0.35,\n"
    "1.235e4,\n";

/// ComponentAnalysisCsvProbe, CASE repeated-component
constexpr std::string_view kRepeatedComponent =
    "# Parameters:,Wind direction:,0.10471975511965977,Angle of attack:,0.0,Roll rate:,0.0,"
    "Active stages:,Stage,Flight configuration:,[No motors]\n"
    "# 4 data points written for 3 variables.\n"
    "# Mach number,CP (Estes Alpha III / Code Verification Rocket) (cm),CP (3 Fin Set) (cm),CP "
    "(Estes Alpha III / Code Verification Rocket) (cm)\n"
    "0,33.056,37.46,33.056\n"
    "1.234e-4,0.04,150,0.04\n"
    "0.35,NaN,0,NaN\n"
    "1.235e4,-25,1250,-25\n";

/// ComponentAnalysisCsvProbe, CASE no-domain-column
constexpr std::string_view kNoDomainColumn =
    "# Parameters:,Wind direction:,0.10471975511965977,Angle of attack:,0.0,Roll rate:,0.0,"
    "Active stages:,Stage,Flight configuration:,[No motors]\n"
    "# 3 data points written for 2 variables.\n"
    "# Mach number,CP (Estes Alpha III / Code Verification Rocket) (cm),CP (3 Fin Set) (cm)\n"
    "0.04,150\n"
    "NaN,0\n"
    "-25,1250\n";

/// ComponentAnalysisCsvProbe, CASE odd-parameters
constexpr std::string_view kOddParameters =
    "# Parameters:,Wind direction:,N/A,Angle of attack:,-0.0,Roll rate:,1.0E7,Active stages:,"
    "Stage,Flight configuration:,[No motors]\n"
    "# 4 data points written for 1 variables.\n"
    "# Mach number,CN\xCE\xB1 (Estes Alpha III / Code Verification Rocket) (\xE2\x80\x8B)\n"
    "0,14.903\n"
    "1.234e-4,0\n"
    "0.35,1e-7\n"
    "1.235e4,1.235e5\n";

/// ComponentAnalysisCsvProbe, CASE small-and-large-parameters
constexpr std::string_view kSmallAndLargeParameters =
    "# Parameters:,Wind direction:,1.0E-5,Mach:,12345.678 \xE2\x80\x8B,Roll rate:,-23.9 rpm,"
    "Active stages:,Stage,Flight configuration:,[No motors]\n"
    "# 4 data points written for 1 variables.\n"
    "# Angle of attack,CN\xCE\xB1 (Estes Alpha III / Code Verification Rocket) (\xE2\x80\x8B)\n"
    "0,14.903\n"
    "1.234e-4,0\n"
    "0.35,1e-7\n"
    "1.235e4,1.235e5\n";

/// ComponentAnalysisCsvProbe, CASE names
constexpr std::string_view kNames =
    "# Parameters:,Wind direction:,0.10471975511965977,Angle of attack:,0.0,Roll rate:,0.0,"
    "Active stages:,Stage <i>one</i>, \xC3\xA9,Flight configuration:,Flight, \"one\" \xC2\xB0\n"
    "# 4 data points written for 1 variables.\n"
    "# Mach number,Pressure CD (Lug, \"the\" one \xC3\x97 2 <b>x</b>) (\xE2\x80\x8B)\n"
    "0,0.01\n"
    "1.234e-4,0.02\n"
    "0.35,0.03\n"
    "1.235e4,0.04\n";

/// ComponentAnalysisCsvProbe, CASE beta-all-stages
constexpr std::string_view kBetaAllStages =
    "# Parameters:,Wind direction:,0.10471975511965977,Angle of attack:,0.0,Roll rate:,0.0,"
    "Active stages:,Sustainer Stage,Booster Stage,Flight configuration:,[B4-3; D21-0]\n"
    "# 2 data points written for 3 variables.\n"
    "# Mach number,CN\xCE\xB1 (Kit-bash Beta) (\xE2\x80\x8B),CN\xCE\xB1 (Sustainer Stage) "
    "(\xE2\x80\x8B),CN\xCE\xB1 (Booster Stage) (\xE2\x80\x8B)\n"
    "0.1,1.25,2.5,3.75\n"
    "0.2,0.5,0.25,0.125\n";

/// ComponentAnalysisCsvProbe, CASE beta-booster-only
constexpr std::string_view kBetaBoosterOnly =
    "# Parameters:,Wind direction:,0.10471975511965977,Angle of attack:,0.0,Roll rate:,0.0,"
    "Active stages:,Booster Stage,Flight configuration:,[; D21-0]\n"
    "# 2 data points written for 3 variables.\n"
    "# Mach number,CN\xCE\xB1 (Kit-bash Beta) (\xE2\x80\x8B),CN\xCE\xB1 (Sustainer Stage) "
    "(\xE2\x80\x8B),CN\xCE\xB1 (Booster Stage) (\xE2\x80\x8B)\n"
    "0.1,1.25,2.5,3.75\n"
    "0.2,0.5,0.25,0.125\n";

/// ComponentAnalysisCsvProbe, CASE sweep-mach
constexpr std::string_view kSweepMach =
    "# Parameters:,Wind direction:,0.10471975511965977,Angle of attack:,0.0,Roll rate:,0.0,"
    "Active stages:,Sustainer,Flight configuration:,[C6-5]\n"
    "# 5 data points written for 2 variables.\n"
    "# Mach number,Total CD (A simple model rocket) (\xE2\x80\x8B),CP (A simple model rocket) "
    "(cm)\n"
    "0,1.336,33.019\n"
    "0.025,0.663,33.02\n"
    "0.05,0.621,33.02\n"
    "0.075,0.621,33.022\n"
    "0.1,0.621,33.023\n";

/// ComponentAnalysisCsvProbe, CASE sweep-aoa
constexpr std::string_view kSweepAoa =
    "% Parameters:;Wind direction:;30\xC2\xB0;Mach:;0.300 \xE2\x80\x8B;Roll rate:;0.159 "
    "r/s;Active stages:;Sustainer;Flight configuration:;[C6-5]\n"
    "% 6 data points written for 5 variables.\n"
    "% Angle of attack;CN\xCE\xB1 (A simple model rocket) (\xE2\x80\x8B);CP (A simple model "
    "rocket) (mm);CP (Trapezoidal fin set) (mm);Total CD (A simple model rocket) "
    "(\xE2\x80\x8B);Roll damping coefficient (Trapezoidal fin set) (\xE2\x80\x8B)\n"
    "0;14.90258;330.55803;374.6;0.63765;0.0203\n"
    "0.10472;17.04339;316.18067;374.6;0.63765;0.0203\n"
    "0.20944;19.13006;305.32908;374.6;0.63765;0.0203\n"
    "0.31416;21.11716;297.05084;374.6;0.63765;0.0203\n"
    "0.41888;22.962;290.70974;374.6;0.63765;0.0203\n"
    "0.5236;24.62586;285.87024;374.6;0.63765;0.0203\n";

// ===================================================================== the cases

using Options = CsvExport::ComponentAnalysisOptions;

constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();
constexpr double kInf = std::numeric_limits<double>::infinity();

// The probe's synthetic branch (alphaBranch()): four rows, the domain values, the CP of the rocket
// and the fins, the CNa of the rocket (and of the nose cone from the third row on), the total CD
// of the rocket and the body tube, the total roll coefficient of the fins and the pressure CD of
// the launch lug.
constexpr std::array<double, 4> kDomain{0.0, 0.0001234, 0.35, 12345.678};
constexpr std::array<double, 4> kCpRocket{0.33055802703513604, 0.0004, kNaN, -0.25};
constexpr std::array<double, 4> kCpFins{0.3745999999999999, 1.5, 0.0, 12.5};
constexpr std::array<double, 4> kCnaRocket{14.902577021149774, 0.0, 1.0E-7, 123456.0};
constexpr std::array<double, 2> kCnaNose{2.0, 0.5};
constexpr std::array<double, 4> kCdRocket{0.6376482208597289, -0.0012, kInf, 2.0};
// NOLINTNEXTLINE(modernize-use-std-numbers): a friction CD (the M7 scout's), no log10(e)
constexpr std::array<double, 4> kCdBody{0.43446, 0.5, -0.0, 1.0E-12};
constexpr std::array<double, 4> kClFins{-0.1275, 0.0, -0.0, 3.0E-5};
constexpr std::array<double, 4> kPressureLug{0.01, 0.02, 0.03, 0.04};

[[nodiscard]] const CADataType& caType(CADataTypeId id)
{
    return CADataType::get(id);
}

[[nodiscard]] const CADomainDataType& domainType(CADataTypeId id)
{
    return CADomainDataType::get(id);
}

/// The unit @p name of the unit group @p group (Unit::noUnit() and a failure when it has none).
[[nodiscard]] const Unit* unitNamed(UnitGroupId group, std::string_view name)
{
    const Unit* const unit = unitGroup(group).getUnit(name);
    if (unit == nullptr)
    {
        ADD_FAILURE() << "no unit " << name;
        return &Unit::noUnit();
    }
    return unit;
}

/// The default unit of @p group.
[[nodiscard]] const Unit* defaultUnitOf(UnitGroupId group)
{
    return &unitGroup(group).getDefaultUnit();
}

/// The fields of an export: the types, the components chosen for each, and their units.
struct Fields
{
    std::vector<const CADataType*> types;
    std::vector<std::vector<Uuid>> components;
    std::vector<const Unit*>       units;
};

/// The options of an export.
[[nodiscard]] Options analysisOptions(std::string_view separator, int decimalPlaces,
                                      bool exponentialNotation, std::string_view commentStarter,
                                      bool analysisComments = true, bool fieldDescriptions = true)
{
    return Options{.fieldSeparator      = std::string(separator),
                   .decimalPlaces       = decimalPlaces,
                   .exponentialNotation = exponentialNotation,
                   .commentStarter      = std::string(commentStarter),
                   .analysisComments    = analysisComments,
                   .fieldDescriptions   = fieldDescriptions};
}

/// What the export of @p branch with @p fields and @p options writes into a stream (and a failure
/// when it fails).
[[nodiscard]] std::string exportedText(const CAParameters& parameters, const CADataBranch& branch,
                                       CADataTypeId domain, const Fields& fields,
                                       const Options&     options     = {},
                                       const Preferences& preferences = InMemoryPreferences())
{
    std::ostringstream out;
    const Result<void> result =
        CsvExport::exportCsv(out, parameters, branch, domainType(domain), fields.types,
                             fields.components, fields.units, preferences, options);
    EXPECT_TRUE(result.has_value()) << (result.has_value() ? "" : result.error().toString());
    return out.str();
}

/// The probe's synthetic cases: TestRockets' Estes Alpha III (its default configuration
/// selected), the parameters theta pi/30, angle of attack 0, Mach 0.3 and roll rate 0 without
/// units, and the default preferences.
struct AlphaCase
{
    TestEstesAlphaIII   alpha;
    InMemoryPreferences preferences;
    CAParameters        parameters{*alpha.rocket, std::numbers::pi / 30, preferences};

    AlphaCase()
    {
        parameters.setAOA(0.0);
        parameters.setMach(0.3);
        parameters.setRollRate(0.0);
    }

    /// The probe's alphaBranch(): the synthetic branch, with the column of @p domain (none for
    /// null).
    [[nodiscard]] CADataBranch branch(const CADomainDataType* domain) const
    {
        CADataBranch branch =
            domain != nullptr ? CADataBranch("Synthetic", {*domain}) : CADataBranch("Synthetic");
        for (std::size_t row = 0; row < kDomain.size(); row++)
        {
            branch.addPoint();
            if (domain != nullptr)
            {
                branch.setDomainValue(*domain, kDomain.at(row));
            }
            branch.setValue(caType(CADataTypeId::CP_X), rocketId(), kCpRocket.at(row));
            branch.setValue(caType(CADataTypeId::CP_X), alpha.fins->getId(), kCpFins.at(row));
            branch.setValue(caType(CADataTypeId::CNA), rocketId(), kCnaRocket.at(row));
            if (row >= 2)
            {
                branch.setValue(caType(CADataTypeId::CNA), alpha.nose->getId(),
                                kCnaNose.at(row - 2));
            }
            branch.setValue(caType(CADataTypeId::TOTAL_CD), rocketId(), kCdRocket.at(row));
            branch.setValue(caType(CADataTypeId::TOTAL_CD), alpha.body->getId(), kCdBody.at(row));
            branch.setValue(caType(CADataTypeId::TOTAL_ROLL_COEFFICIENT), alpha.fins->getId(),
                            kClFins.at(row));
            branch.setValue(caType(CADataTypeId::PRESSURE_CD), alpha.lug->getId(),
                            kPressureLug.at(row));
        }
        return branch;
    }

    /// The synthetic branch with the column of the domain type @p id.
    [[nodiscard]] CADataBranch branch(CADataTypeId id) const { return branch(&domainType(id)); }

    [[nodiscard]] Uuid rocketId() const { return alpha.rocket->getId(); }

    /// The probe's three fields: the CP of the rocket and the fins in @p lengthUnit, the CNa of the
    /// rocket and the nose cone, the total CD of the rocket and the body tube.
    [[nodiscard]] Fields threeFields(const Unit* lengthUnit) const
    {
        return Fields{.types      = {&caType(CADataTypeId::CP_X), &caType(CADataTypeId::CNA),
                                     &caType(CADataTypeId::TOTAL_CD)},
                      .components = {{rocketId(), alpha.fins->getId()},
                                     {rocketId(), alpha.nose->getId()},
                                     {rocketId(), alpha.body->getId()}},
                      .units      = {lengthUnit, &Unit::noUnit(), &Unit::noUnit()}};
    }

    /// The export of the synthetic branch over the Mach number with the three fields (the CP in
    /// cm) and @p options.
    [[nodiscard]] std::string exportThree(const Options& options) const
    {
        return exportedText(parameters, branch(CADataTypeId::MACH), CADataTypeId::MACH,
                            threeFields(defaultUnitOf(UnitGroupId::LENGTH)), options, preferences);
    }

    /// The export of @p branch over the Mach number with the three fields (the CP in cm) and the
    /// default options into @p stream.
    [[nodiscard]] Result<void> exportTo(std::ostream& stream, const CADataBranch& branch) const
    {
        const Fields fields = threeFields(defaultUnitOf(UnitGroupId::LENGTH));
        return CsvExport::exportCsv(stream, parameters, branch, domainType(CADataTypeId::MACH),
                                    fields.types, fields.components, fields.units, preferences, {});
    }

    /// The export of the synthetic branch over the Mach number with the fields @p types, the
    /// components @p components and the units @p units, with the default options.
    [[nodiscard]] std::string exportMach(std::vector<const CADataType*> types,
                                         std::vector<std::vector<Uuid>> components,
                                         std::vector<const Unit*>       units) const
    {
        return exportedText(parameters, branch(CADataTypeId::MACH), CADataTypeId::MACH,
                            Fields{.types      = std::move(types),
                                   .components = std::move(components),
                                   .units      = std::move(units)},
                            {}, preferences);
    }
};

// ===================================================================== the tests

TEST(CsvExportComponentAnalysisOptions, AreTheDefaultsOfOpenRocketsExportDialog)
{
    // CAExportPanel's CsvOptionPanel with a fresh preference store: ",", 3 decimal places,
    // exponential notation, "#", and both of its boxes ticked.
    const Options options;
    EXPECT_EQ(options.fieldSeparator, ",");
    EXPECT_EQ(options.decimalPlaces, 3);
    EXPECT_TRUE(options.exponentialNotation);
    EXPECT_EQ(options.commentStarter, "#");
    EXPECT_TRUE(options.analysisComments);
    EXPECT_TRUE(options.fieldDescriptions);
}

TEST(CsvExportComponentAnalysis, WritesTheDefaultsAsOpenRocket)
{
    const DefaultUnitsGuard units;
    const AlphaCase         alpha;
    EXPECT_EQ(alpha.exportThree({}), kDefaults);
}

// The parameters line leaves out the swept parameter and writes the others in the parameters'
// units (Unit::toStringUnit()), or as Java's Double.toString() without one; the domain values are
// written in SI units whatever the parameters' units (radians here: OpenRocket's behaviour, kept).
TEST(CsvExportComponentAnalysis, LeavesOutTheSweptParameterAndWritesTheOthersInTheirUnits)
{
    const DefaultUnitsGuard units;
    const AlphaCase         alpha;

    CAParameters aoaDomain(alpha.parameters);
    aoaDomain.setThetaUnit(unitNamed(UnitGroupId::ANGLE, "\xC2\xB0"));
    aoaDomain.setMachUnit(defaultUnitOf(UnitGroupId::COEFFICIENT));
    aoaDomain.setRollRateUnit(unitNamed(UnitGroupId::ROLL, "rpm"));
    EXPECT_EQ(exportedText(aoaDomain, alpha.branch(CADataTypeId::AOA), CADataTypeId::AOA,
                           alpha.threeFields(unitNamed(UnitGroupId::LENGTH, "mm")), {},
                           alpha.preferences),
              kAoaDomainUnits);

    CAParameters windDomain(alpha.parameters);
    windDomain.setAOA(5 * (std::numbers::pi / 180));  // Java's Math.toRadians(5)
    windDomain.setRollRate(1.0);
    windDomain.setAOAUnit(unitNamed(UnitGroupId::ANGLE, "rad"));
    windDomain.setRollRateUnit(unitNamed(UnitGroupId::ROLL, "\xC2\xB0/s"));
    const Fields finFields{
        .types      = {&caType(CADataTypeId::CP_X), &caType(CADataTypeId::TOTAL_ROLL_COEFFICIENT)},
        .components = {{alpha.alpha.fins->getId()}, {alpha.alpha.fins->getId()}},
        .units      = {unitNamed(UnitGroupId::LENGTH, "in"), &Unit::noUnit()}};
    EXPECT_EQ(exportedText(windDomain, alpha.branch(CADataTypeId::WIND_DIRECTION),
                           CADataTypeId::WIND_DIRECTION, finFields, {}, alpha.preferences),
              kWindDomainUnits);

    CAParameters rollDomain(alpha.parameters);
    rollDomain.setThetaUnit(unitNamed(UnitGroupId::ANGLE, "arcmin"));
    rollDomain.setAOAUnit(unitNamed(UnitGroupId::ANGLE, "\xC2\xB0"));
    rollDomain.setMachUnit(defaultUnitOf(UnitGroupId::COEFFICIENT));
    const Fields cnaField{.types      = {&caType(CADataTypeId::CNA)},
                          .components = {{alpha.rocketId()}},
                          .units      = {&Unit::noUnit()}};
    EXPECT_EQ(exportedText(rollDomain, alpha.branch(CADataTypeId::ROLL_RATE),
                           CADataTypeId::ROLL_RATE, cnaField, {}, alpha.preferences),
              kRollDomainUnits);
}

TEST(CsvExportComponentAnalysis, WritesTheSeparatorsAndCommentStartersAsOpenRocket)
{
    const DefaultUnitsGuard units;
    const AlphaCase         alpha;
    EXPECT_EQ(alpha.exportThree(analysisOptions(";", 3, true, "%")), kSeparatorSemicolon);
    EXPECT_EQ(alpha.exportThree(analysisOptions(" ", 3, true, ";")), kSeparatorSpace);
    EXPECT_EQ(alpha.exportThree(analysisOptions("\t", 3, true, "//")), kSeparatorTab);
}

TEST(CsvExportComponentAnalysis, WritesTheNumbersAsOpenRocket)
{
    const DefaultUnitsGuard units;
    const AlphaCase         alpha;
    EXPECT_EQ(alpha.exportThree(analysisOptions(",", 0, false, "#")), kDecimals0Plain);
    EXPECT_EQ(alpha.exportThree(analysisOptions(",", 1, true, "#")), kDecimals1Exponential);
    EXPECT_EQ(alpha.exportThree(analysisOptions(",", 8, true, "#")), kDecimals8Exponential);
    EXPECT_EQ(alpha.exportThree(analysisOptions(",", 15, false, "#")), kDecimals15Plain);
    // A negative number of decimal places counts as 0 (Java's Formatter throws).
    EXPECT_EQ(alpha.exportThree(analysisOptions(",", -2, false, "#")), kDecimals0Plain);
}

TEST(CsvExportComponentAnalysis, WritesTheCommentsOnlyWhenAsked)
{
    const DefaultUnitsGuard units;
    const AlphaCase         alpha;
    EXPECT_EQ(alpha.exportThree(analysisOptions(",", 3, true, "#", false, true)),
              kNoAnalysisComments);
    EXPECT_EQ(alpha.exportThree(analysisOptions(",", 3, true, "#", true, false)),
              kNoFieldDescriptions);
    EXPECT_EQ(alpha.exportThree(analysisOptions(",", 3, true, "#", false, false)), kNoComments);
}

// Java's field descriptions put the separator after every component of a field but the last,
// and between the components of the last field: a last field without components leaves one at
// the end of the line (its rows have none), and so does an export without components. A
// component chosen twice is written twice.
TEST(CsvExportComponentAnalysis, SeparatesTheFieldDescriptionsAsOpenRocket)
{
    const DefaultUnitsGuard units;
    const AlphaCase         alpha;
    const CADataType* const cp     = &caType(CADataTypeId::CP_X);
    const CADataType* const cna    = &caType(CADataTypeId::CNA);
    const CADataType* const cd     = &caType(CADataTypeId::TOTAL_CD);
    const Unit* const       cm     = defaultUnitOf(UnitGroupId::LENGTH);
    const Unit* const       none   = &Unit::noUnit();
    const Uuid              rocket = alpha.rocketId();
    const Uuid              fins   = alpha.alpha.fins->getId();

    EXPECT_EQ(alpha.exportMach({cp, cna, cd}, {{rocket}, {}, {rocket}}, {cm, none, none}),
              kEmptyMiddle);
    EXPECT_EQ(alpha.exportMach({cp, cna, cd}, {{rocket}, {rocket}, {}}, {cm, none, none}),
              kEmptyLast);
    EXPECT_EQ(alpha.exportMach({cna}, {{}}, {none}), kEmptyOnly);
    EXPECT_EQ(alpha.exportMach({}, {}, {}), kNoFields);
    EXPECT_EQ(alpha.exportMach({cp}, {{rocket, fins, rocket}}, {cm}), kRepeatedComponent);
}

// A branch without a column of the domain type gives its getLength() rows without a domain
// value. (Java's branch, made without a type, opens its first row before it has a column, so
// that the first row's values are lost: CADataBranch's, the same here.)
TEST(CsvExportComponentAnalysis, WritesABranchWithoutADomainColumnAsOpenRocket)
{
    const DefaultUnitsGuard units;
    const AlphaCase         alpha;
    const Fields            fields{.types      = {&caType(CADataTypeId::CP_X)},
                                   .components = {{alpha.rocketId(), alpha.alpha.fins->getId()}},
                                   .units      = {defaultUnitOf(UnitGroupId::LENGTH)}};
    EXPECT_EQ(exportedText(alpha.parameters, alpha.branch(nullptr), CADataTypeId::MACH, fields, {},
                           alpha.preferences),
              kNoDomainColumn);
}

// A parameter without a unit is written as Java's Double.toString() writes it ("-0.0", "1.0E7",
// "1.0E-5"), one with a unit through Unit::toStringUnit() ("N/A" for NaN).
TEST(CsvExportComponentAnalysis, WritesTheParametersAsJavaPrintsThem)
{
    const DefaultUnitsGuard units;
    const AlphaCase         alpha;
    const Fields            cnaField{.types      = {&caType(CADataTypeId::CNA)},
                                     .components = {{alpha.rocketId()}},
                                     .units      = {&Unit::noUnit()}};

    CAParameters odd(alpha.parameters);
    odd.setTheta(kNaN);
    odd.setThetaUnit(unitNamed(UnitGroupId::ANGLE, "\xC2\xB0"));
    odd.setAOA(-0.0);
    odd.setRollRate(1.0E7);
    EXPECT_EQ(exportedText(odd, alpha.branch(CADataTypeId::MACH), CADataTypeId::MACH, cnaField, {},
                           alpha.preferences),
              kOddParameters);

    CAParameters small(alpha.parameters);
    small.setTheta(1.0E-5);
    small.setMach(12345.678);
    small.setMachUnit(defaultUnitOf(UnitGroupId::COEFFICIENT));
    small.setRollRate(-2.5);
    small.setRollRateUnit(unitNamed(UnitGroupId::ROLL, "rpm"));
    EXPECT_EQ(exportedText(small, alpha.branch(CADataTypeId::AOA), CADataTypeId::AOA, cnaField, {},
                           alpha.preferences),
              kSmallAndLargeParameters);
}

// The names of the components, the stages and the configuration are written as they are, with
// their commas, quotes and HTML; only the types' names lose their HTML.
TEST(CsvExportComponentAnalysis, WritesTheNamesAsTheyAre)
{
    const DefaultUnitsGuard units;
    const AlphaCase         alpha;
    const CADataBranch      branch = alpha.branch(CADataTypeId::MACH);
    alpha.alpha.lug->setName("Lug, \"the\" one \xC3\x97 2 <b>x</b>");
    alpha.alpha.stage->setName("Stage <i>one</i>, \xC3\xA9");
    alpha.alpha.rocket->getSelectedConfiguration().setName("Flight, \"one\" \xC2\xB0");
    const Fields fields{.types      = {&caType(CADataTypeId::PRESSURE_CD)},
                        .components = {{alpha.alpha.lug->getId()}},
                        .units      = {&Unit::noUnit()}};
    EXPECT_EQ(
        exportedText(alpha.parameters, branch, CADataTypeId::MACH, fields, {}, alpha.preferences),
        kNames);
}

// The active stages of the selected configuration, and its name made from their motors.
TEST(CsvExportComponentAnalysis, WritesTheActiveStagesAndTheConfigurationsName)
{
    const DefaultUnitsGuard   units;
    const TestBeta            beta;
    const InMemoryPreferences preferences;
    CAParameters              parameters(*beta.rocket, std::numbers::pi / 30, preferences);
    parameters.setAOA(0.0);
    parameters.setMach(0.3);
    parameters.setRollRate(0.0);

    const CADomainDataType&                    mach = domainType(CADataTypeId::MACH);
    const CADataType&                          cna  = caType(CADataTypeId::CNA);
    CADataBranch                               branch("Beta", {mach});
    const std::array<std::array<double, 3>, 2> values{{{1.25, 2.5, 3.75}, {0.5, 0.25, 0.125}}};
    for (std::size_t row = 0; row < values.size(); row++)
    {
        branch.addPoint();
        branch.setDomainValue(mach, 0.1 * static_cast<double>(row + 1));
        branch.setValue(cna, beta.rocket->getId(), values.at(row)[0]);
        branch.setValue(cna, beta.stage->getId(), values.at(row)[1]);
        branch.setValue(cna, beta.boosterStage->getId(), values.at(row)[2]);
    }
    const Fields fields{
        .types      = {&cna},
        .components = {{beta.rocket->getId(), beta.stage->getId(), beta.boosterStage->getId()}},
        .units      = {&Unit::noUnit()}};

    EXPECT_EQ(exportedText(parameters, branch, CADataTypeId::MACH, fields, {}, preferences),
              kBetaAllStages);
    beta.rocket->getSelectedConfiguration().setOnlyStage(1);
    EXPECT_EQ(exportedText(parameters, branch, CADataTypeId::MACH, fields, {}, preferences),
              kBetaBoosterOnly);
}

/// The component of @p rocket named @p name, or null.
[[nodiscard]] const RocketComponent* componentNamedIn(const Rocket& rocket, std::string_view name)
{
    for (const RocketComponent& component : rocket.subtree())
    {
        if (component.getName() == name)
        {
            return &component;
        }
    }
    return nullptr;
}

/// The branch of a sweep that has to succeed; an empty branch (and a failure) when it failed.
[[nodiscard]] CADataBranch sweptBranch(Result<CADataBranch> sweep)
{
    if (!sweep.has_value())
    {
        ADD_FAILURE() << "the sweep failed: " << sweep.error().message;
        return CADataBranch{"failed"};
    }
    return std::move(*sweep);
}

// The export of real sweeps of the example (its automatic dimensions settled) with OpenRocket's
// own sweep: the analysis scout's Mach numbers 0 to 0.1 with the defaults, and the angles of
// attack 0 to 30 degrees with the parameters' units, ";", 5 decimals without the exponential
// notation and "%". (The values are those of the force analysis, golden-checked elsewhere; the
// few decimals written leave the last bits of the platforms' libm out.)
TEST(CsvExportComponentAnalysis, WritesTheSweepsOfASimpleModelRocketAsOpenRocket)
{
    const DefaultUnitsGuard    units;
    const GoldenExample* const example = findGoldenExample("A simple model rocket.ork");
    ASSERT_NE(example, nullptr);
    const Result<LoadedDocument> loaded = loadSettledGoldenExample(*example);
    ASSERT_TRUE(loaded.has_value()) << loaded.error().message;
    const Rocket&             rocket = loaded->document->getRocket();
    const InMemoryPreferences preferences;
    BarrowmanCalculator       calculator;

    CAParameters machParameters(rocket, std::numbers::pi / 30, preferences);
    machParameters.setAOA(0.0);
    machParameters.setRollRate(0.0);
    const CADataBranch mach =
        sweptBranch(CAParameterSweep(machParameters, calculator, rocket)
                        .sweep(domainType(CADataTypeId::MACH), 0.0, 0.1, 0.025));
    const Fields machFields{.types = {&caType(CADataTypeId::TOTAL_CD), &caType(CADataTypeId::CP_X)},
                            .components = {{rocket.getId()}, {rocket.getId()}},
                            .units      = {&Unit::noUnit(), defaultUnitOf(UnitGroupId::LENGTH)}};
    EXPECT_EQ(exportedText(machParameters, mach, CADataTypeId::MACH, machFields, {}, preferences),
              kSweepMach);

    CAParameters attack(rocket, std::numbers::pi / 6, preferences);
    attack.setMach(0.3);
    attack.setRollRate(1.0);
    attack.setThetaUnit(unitNamed(UnitGroupId::ANGLE, "\xC2\xB0"));
    attack.setMachUnit(defaultUnitOf(UnitGroupId::COEFFICIENT));
    attack.setRollRateUnit(unitNamed(UnitGroupId::ROLL, "r/s"));
    const CADataBranch aoa = sweptBranch(CAParameterSweep(attack, calculator, rocket)
                                             .sweep(domainType(CADataTypeId::AOA), 0.0,
                                                    std::numbers::pi / 6, std::numbers::pi / 30));
    const RocketComponent* const fins = componentNamedIn(rocket, "Trapezoidal fin set");
    ASSERT_NE(fins, nullptr);
    const Fields aoaFields{
        .types = {&caType(CADataTypeId::CNA), &caType(CADataTypeId::CP_X),
                  &caType(CADataTypeId::TOTAL_CD), &caType(CADataTypeId::ROLL_DAMPING_COEFFICIENT)},
        .components = {{rocket.getId()},
                       {rocket.getId(), fins->getId()},
                       {rocket.getId()},
                       {fins->getId()}},
        .units      = {&Unit::noUnit(), unitNamed(UnitGroupId::LENGTH, "mm"), &Unit::noUnit(),
                       &Unit::noUnit()}};
    EXPECT_EQ(exportedText(attack, aoa, CADataTypeId::AOA, aoaFields,
                           analysisOptions(";", 5, false, "%"), preferences),
              kSweepAoa);
}

// OpenRocket bug 132 (its core part): a chosen component the branch has no column for, or the
// rocket no longer holds, is left out as if it had not been chosen (a field none of whose chosen
// components is left is left out too). Java throws a NullPointerException at CSVExport.java:233
// after the comments and the field descriptions (the probe's CASE bug132: the launch lug chosen
// for CNa, which the branch has only for the rocket and the nose cone).
TEST(CsvExportComponentAnalysis, LeavesOutAChosenComponentTheBranchOrTheRocketLacks)
{
    const DefaultUnitsGuard units;
    const AlphaCase         alpha;
    const CADataType* const cp     = &caType(CADataTypeId::CP_X);
    const CADataType* const cna    = &caType(CADataTypeId::CNA);
    const Unit* const       cm     = defaultUnitOf(UnitGroupId::LENGTH);
    const Unit* const       none   = &Unit::noUnit();
    const Uuid              rocket = alpha.rocketId();
    const Uuid              lug    = alpha.alpha.lug->getId();
    const TestEstesAlphaIII other;

    // The probe's case: the CNa of the launch lug, which the branch lacks.
    const std::string withoutCna = alpha.exportMach({cp}, {{rocket}}, {cm});
    EXPECT_EQ(alpha.exportMach({cp, cna}, {{rocket}, {lug}}, {cm, none}), withoutCna);
    EXPECT_EQ(withoutCna,
              "# Parameters:,Wind direction:,0.10471975511965977,Angle of attack:,0.0,Roll rate:,"
              "0.0,Active stages:,Stage,Flight configuration:,[No motors]\n"
              "# 4 data points written for 1 variables.\n"
              "# Mach number,CP (Estes Alpha III / Code Verification Rocket) (cm)\n"
              "0,33.056\n"
              "1.234e-4,0.04\n"
              "0.35,NaN\n"
              "1.235e4,-25\n");

    // The lug left out of a field that keeps the rocket; a component of another rocket (the
    // branch lacks it too).
    EXPECT_EQ(alpha.exportMach({cna}, {{lug, rocket, other.rocket->getId()}}, {none}),
              alpha.exportMach({cna}, {{rocket}}, {none}));
    EXPECT_EQ(alpha.exportMach({cp, cna}, {{rocket}, {lug}}, {cm, none}),
              alpha.exportMach({cp}, {{rocket}}, {cm}));

    // A component the branch has a column for, removed from the design after the sweep.
    const CADataBranch branch = alpha.branch(CADataTypeId::MACH);
    const Uuid         nose   = alpha.alpha.nose->getId();
    const Fields       withNose{.types = {cna}, .components = {{rocket, nose}}, .units = {none}};
    const Fields       withoutNose{.types = {cna}, .components = {{rocket}}, .units = {none}};
    const std::string  before =
        exportedText(alpha.parameters, branch, CADataTypeId::MACH, withNose, {}, alpha.preferences);
    EXPECT_NE(before, exportedText(alpha.parameters, branch, CADataTypeId::MACH, withoutNose, {},
                                   alpha.preferences));
    const std::unique_ptr<RocketComponent> removed =
        alpha.alpha.stage->removeChild(alpha.alpha.nose);
    ASSERT_NE(removed, nullptr);
    EXPECT_EQ(
        exportedText(alpha.parameters, branch, CADataTypeId::MACH, withNose, {}, alpha.preferences),
        exportedText(alpha.parameters, branch, CADataTypeId::MACH, withoutNose, {},
                     alpha.preferences));
}

/// The message of the BugError an export of @p fields throws (bugText()), "<none>" when it throws
/// none; nothing may be written.
[[nodiscard]] std::string analysisExportBugText(const AlphaCase& alpha, const Fields& fields)
{
    std::ostringstream out;
    const CADataBranch branch = alpha.branch(CADataTypeId::MACH);
    std::string        text   = bugText([&] {
        const Result<void> result = CsvExport::exportCsv(
            out, alpha.parameters, branch, domainType(CADataTypeId::MACH), fields.types,
            fields.components, fields.units, alpha.preferences, {});
        EXPECT_FALSE(result.has_value()) << "no BugError, and the export succeeded";
    });
    EXPECT_EQ(out.str(), "") << "nothing is written";
    return text;
}

// Fields, components and units of different lengths, a null field or unit and a type given twice
// are programming errors (Java: the IllegalArgumentExceptions with the same messages, a
// NullPointerException, and a map that cannot hold a type twice), found before anything is
// written or a file is opened.
TEST(CsvExportComponentAnalysis, ArgumentsThatDoNotMatchAreABug)
{
    const AlphaCase         alpha;
    const CADataType* const cp     = &caType(CADataTypeId::CP_X);
    const CADataType* const cna    = &caType(CADataTypeId::CNA);
    const Unit* const       none   = &Unit::noUnit();
    const Uuid              rocket = alpha.rocketId();

    EXPECT_EQ(
        analysisExportBugText(
            alpha, Fields{.types = {cp, cna}, .components = {{rocket}, {rocket}}, .units = {none}}),
        "fields and units lengths must be equal (2 vs 1)");
    EXPECT_EQ(
        analysisExportBugText(
            alpha, Fields{.types = {cp, cna}, .components = {{rocket}}, .units = {none, none}}),
        "fields and components lengths must be equal (2 vs 1)");
    EXPECT_NE(analysisExportBugText(
                  alpha, Fields{.types = {nullptr}, .components = {{rocket}}, .units = {none}}),
              "<none>");
    EXPECT_NE(analysisExportBugText(
                  alpha, Fields{.types = {cp}, .components = {{rocket}}, .units = {nullptr}}),
              "<none>");
    EXPECT_EQ(analysisExportBugText(alpha, Fields{.types      = {cp, cna, cp},
                                                  .components = {{rocket}, {rocket}, {rocket}},
                                                  .units      = {none, none, none}}),
              "the fields hold the type 'CP' twice");

    const TempDir                        dir;
    const std::filesystem::path          file   = dir.resolve("bug.csv");
    const CADataBranch                   branch = alpha.branch(CADataTypeId::MACH);
    const std::vector<const CADataType*> types{cp, cna};
    const std::vector<std::vector<Uuid>> components{{rocket}, {rocket}};
    const std::vector<const Unit*>       units{none};
    Result<void>                         fileResult;
    EXPECT_THROW(fileResult = CsvExport::exportCsv(file, alpha.parameters, branch,
                                                   domainType(CADataTypeId::MACH), types,
                                                   components, units, alpha.preferences, {}),
                 BugError);
    EXPECT_FALSE(std::filesystem::exists(file));
}

// A stream that fails is an I/O error: one that has failed already, one that fails part of the
// way (it holds what it took), and one that throws on failure, whose exception does not leave
// the export.
TEST(CsvExportComponentAnalysis, AStreamThatFailsIsAnIoError)
{
    const DefaultUnitsGuard units;
    const AlphaCase         alpha;
    const CADataBranch      branch = alpha.branch(CADataTypeId::MACH);

    std::ostringstream failed;
    failed.setstate(std::ios::badbit);
    const Result<void> result = alpha.exportTo(failed, branch);
    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, ErrorCode::IO);
    EXPECT_EQ(result.error().message, "error while writing the CSV data");

    LimitedBuffer      partBuffer(kDefaults.size() - 3);
    std::ostream       part(&partBuffer);
    const Result<void> partResult = alpha.exportTo(part, branch);
    ASSERT_FALSE(partResult.has_value());
    EXPECT_EQ(partResult.error().code, ErrorCode::IO);
    EXPECT_EQ(partBuffer.text(), kDefaults.substr(0, kDefaults.size() - 3));

    LimitedBuffer throwingBuffer(10);
    std::ostream  throwing(&throwingBuffer);
    throwing.exceptions(std::ios::badbit | std::ios::failbit);
    Result<void> throwingResult;
    EXPECT_NO_THROW(throwingResult = alpha.exportTo(throwing, branch));
    ASSERT_FALSE(throwingResult.has_value());
    EXPECT_EQ(throwingResult.error().code, ErrorCode::IO);
}

// A file is written in binary mode, every line ending with '\n' on every platform, and replaces
// what the file held; a file that cannot be opened is an I/O error.
TEST(CsvExportComponentAnalysis, WritesAFileWithNewlinesOnly)
{
    const DefaultUnitsGuard     units;
    const AlphaCase             alpha;
    const TempDir               dir;
    const std::filesystem::path file   = dir.write("out.csv", std::string(1000, 'x'));
    const CADataBranch          branch = alpha.branch(CADataTypeId::MACH);
    const Fields                fields = alpha.threeFields(defaultUnitOf(UnitGroupId::LENGTH));
    const Result<void>          result =
        CsvExport::exportCsv(file, alpha.parameters, branch, domainType(CADataTypeId::MACH),
                             fields.types, fields.components, fields.units, alpha.preferences, {});
    ASSERT_TRUE(result.has_value()) << result.error().toString();
    const Result<std::string> text = readTextFile(file);
    ASSERT_TRUE(text.has_value());
    EXPECT_EQ(*text, kDefaults);

    const std::filesystem::path missing = dir.resolve("missing") / "out.csv";
    const Result<void>          failed =
        CsvExport::exportCsv(missing, alpha.parameters, branch, domainType(CADataTypeId::MACH),
                             fields.types, fields.components, fields.units, alpha.preferences, {});
    ASSERT_FALSE(failed.has_value());
    EXPECT_EQ(failed.error().code, ErrorCode::IO);
    EXPECT_EQ(failed.error().message,
              std::format("cannot open '{}' for writing", pathToUtf8(missing)));
    EXPECT_FALSE(std::filesystem::exists(missing));
}

// Every text is written as valid UTF-8 (Java's Strings hold no malformed UTF-8): a malformed
// sequence in a component's, a stage's or the configuration's name, the field separator or the
// comment starter becomes U+FFFD.
TEST(CsvExportComponentAnalysis, WritesValidUtf8)
{
    const DefaultUnitsGuard units;
    const AlphaCase         alpha;
    const CADataBranch      branch = alpha.branch(CADataTypeId::MACH);
    alpha.alpha.lug->setName("Bad \xFF lug");
    alpha.alpha.stage->setName("Bad \xC3 stage");
    alpha.alpha.rocket->getSelectedConfiguration().setName("Bad \xFF flight");
    const Fields fields{.types      = {&caType(CADataTypeId::PRESSURE_CD)},
                        .components = {{alpha.alpha.lug->getId()}},
                        .units      = {&Unit::noUnit()}};

    const std::string replaced  = "\xEF\xBF\xBD";  // U+FFFD
    const std::string separator = ";" + replaced;
    const std::string expected =
        replaced + " Parameters:" + separator + "Wind direction:" + separator +
        "0.10471975511965977" + separator + "Angle of attack:" + separator + "0.0" + separator +
        "Roll rate:" + separator + "0.0" + separator + "Active stages:" + separator + "Bad " +
        replaced + " stage" + separator + "Flight configuration:" + separator + "Bad " + replaced +
        " flight\n" + replaced + " 4 data points written for 1 variables.\n" + replaced +
        " Mach number" + separator + "Pressure CD (Bad " + replaced + " lug) (\xE2\x80\x8B)\n" +
        "0" + separator + "0.01\n" + "1.234e-4" + separator + "0.02\n" + "0.35" + separator +
        "0.03\n" + "1.235e4" + separator + "0.04\n";
    EXPECT_EQ(exportedText(alpha.parameters, branch, CADataTypeId::MACH, fields,
                           analysisOptions(";\xC3", 3, true, "\xE2\x82"), alpha.preferences),
              expected);
}

}  // namespace
}  // namespace QtRocket::Test

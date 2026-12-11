package probe;

import java.lang.reflect.Field;
import java.lang.reflect.Modifier;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

import com.google.inject.Guice;
import com.google.inject.Injector;
import com.google.inject.util.Modules;

import info.openrocket.core.ServicesForTesting;
import info.openrocket.core.componentanalysis.CADataBranch;
import info.openrocket.core.componentanalysis.CADataType;
import info.openrocket.core.componentanalysis.CADataTypeGroup;
import info.openrocket.core.componentanalysis.CADomainDataType;
import info.openrocket.core.componentanalysis.CAParameters;
import info.openrocket.core.document.OpenRocketDocumentFactory;
import info.openrocket.core.plugin.PluginModule;
import info.openrocket.core.rocketcomponent.AxialStage;
import info.openrocket.core.rocketcomponent.BodyTube;
import info.openrocket.core.rocketcomponent.Bulkhead;
import info.openrocket.core.rocketcomponent.CenteringRing;
import info.openrocket.core.rocketcomponent.EllipticalFinSet;
import info.openrocket.core.rocketcomponent.EngineBlock;
import info.openrocket.core.rocketcomponent.FlightConfiguration;
import info.openrocket.core.rocketcomponent.FreeformFinSet;
import info.openrocket.core.rocketcomponent.InnerTube;
import info.openrocket.core.rocketcomponent.LaunchLug;
import info.openrocket.core.rocketcomponent.MassComponent;
import info.openrocket.core.rocketcomponent.NoseCone;
import info.openrocket.core.rocketcomponent.Parachute;
import info.openrocket.core.rocketcomponent.ParallelStage;
import info.openrocket.core.rocketcomponent.PodSet;
import info.openrocket.core.rocketcomponent.RailButton;
import info.openrocket.core.rocketcomponent.Rocket;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.rocketcomponent.ShockCord;
import info.openrocket.core.rocketcomponent.Streamer;
import info.openrocket.core.rocketcomponent.Transition;
import info.openrocket.core.rocketcomponent.TrapezoidFinSet;
import info.openrocket.core.rocketcomponent.TubeCoupler;
import info.openrocket.core.rocketcomponent.TubeFinSet;
import info.openrocket.core.startup.Application;
import info.openrocket.core.unit.UnitGroup;
import info.openrocket.core.util.TestRockets;

/**
 * Milestone 7 run 1, part A1: OpenRocket's component analysis types (core componentanalysis: CADataTypeGroup,
 * CADataType, CADomainDataType), what a CADataBranch sorts them into, which component classes each type is
 * relevant for, the components calculateComponentsForType() gives for the Estes Alpha III of TestRockets, and
 * what a CAParameters clone shares with its original (OpenRocket bug 128), on OpenRocket's core with
 * ServicesForTesting. tests/core/componentanalysis/ pins what it prints by hand (expected.txt; see ../README.md).
 */
public class ComponentAnalysisTypesProbe {
	static String escape(String text) {
		StringBuilder out = new StringBuilder();
		for (char c : text.toCharArray()) {
			if (c < 0x20 || c > 0x7e) {
				out.append(String.format("\\u%04x", (int) c));
			} else {
				out.append(c);
			}
		}
		return out.toString();
	}

	static String bits(double value) {
		return String.format("%016x", Double.doubleToRawLongBits(value));
	}

	static String unitGroupName(UnitGroup group) throws Exception {
		for (Field field : UnitGroup.class.getDeclaredFields()) {
			if (Modifier.isStatic(field.getModifiers()) && field.getType() == UnitGroup.class) {
				field.setAccessible(true);
				if (field.get(null) == group) {
					return field.getName();
				}
			}
		}
		return "?";
	}

	static void type(String kind, CADataType type) throws Exception {
		System.out.println(kind + " name=\"" + escape(type.getName()) + "\" symbol=\"" + type.getSymbol() + "\" units="
				+ unitGroupName(type.getUnitGroup()) + " group=\"" + type.getGroup().getName() + "\" priority="
				+ type.getPriority() + " hashCode=" + type.hashCode() + " toString=\"" + escape(type.toString()) + "\"");
	}

	static String names(List<RocketComponent> components) {
		List<String> names = new ArrayList<>();
		for (RocketComponent component : components) {
			names.add(component.getClass().getSimpleName() + ":" + component.getName());
		}
		return String.join(", ", names);
	}

	public static void main(String[] args) throws Exception {
		Injector injector = Guice.createInjector(Modules.override(new ServicesForTesting()).with(new PluginModule()));
		Application.setInjector(injector);

		for (CADataTypeGroup group : new CADataTypeGroup[] { CADataTypeGroup.DOMAIN_PARAMETER,
				CADataTypeGroup.STABILITY, CADataTypeGroup.DRAG, CADataTypeGroup.ROLL }) {
			System.out.println("GROUP name=\"" + group.getName() + "\" priority=" + group.getPriority()
					+ " toString=\"" + group + "\"");
		}
		for (CADataType type : CADataType.ALL_TYPES) {
			type("TYPE", type);
		}
		for (CADomainDataType type : CADomainDataType.ALL_DOMAIN_TYPES) {
			type("DOMAIN", type);
			System.out.println("DOMAIN \"" + type.getName() + "\" min=" + bits(type.getMin()) + " max="
					+ bits(type.getMax()) + " delta=" + bits(type.getDelta()) + " minDelta=" + bits(type.getMinDelta())
					+ " (" + type.getMin() + ", " + type.getMax() + ", " + type.getDelta() + ", " + type.getMinDelta()
					+ ")");
		}

		// The order getTypes() sorts every type into (Arrays.sort by compareTo, stable)
		CADataBranch branch = new CADataBranch("all", CADataType.TOTAL_ROLL_COEFFICIENT, CADomainDataType.ROLL_RATE,
				CADataType.TOTAL_CD, CADomainDataType.MACH, CADataType.CP_X, CADomainDataType.WIND_DIRECTION,
				CADataType.ROLL_FORCING_COEFFICIENT, CADataType.PRESSURE_CD, CADataType.CNa, CADomainDataType.AOA,
				CADataType.BASE_CD, CADataType.FRICTION_CD, CADataType.PER_INSTANCE_CD,
				CADataType.ROLL_DAMPING_COEFFICIENT);
		List<String> sorted = new ArrayList<>();
		for (CADataType type : branch.getTypes()) {
			sorted.add(type.getSymbol());
		}
		System.out.println("SORTED " + String.join(" ", sorted));

		// Which component classes each type is relevant for
		List<CADataType> allTypes = new ArrayList<>(Arrays.asList(CADataType.ALL_TYPES));
		allTypes.addAll(Arrays.asList(CADomainDataType.ALL_DOMAIN_TYPES));
		RocketComponent[] components = { new Rocket(), new AxialStage(), new ParallelStage(), new PodSet(),
				new NoseCone(), new BodyTube(), new Transition(), new TrapezoidFinSet(), new EllipticalFinSet(),
				new FreeformFinSet(), new TubeFinSet(), new LaunchLug(), new RailButton(), new InnerTube(),
				new TubeCoupler(), new CenteringRing(), new Bulkhead(), new EngineBlock(), new MassComponent(),
				new ShockCord(), new Parachute(), new Streamer() };
		for (RocketComponent component : components) {
			StringBuilder flags = new StringBuilder();
			for (CADataType type : allTypes) {
				flags.append(CADataType.isComponentRelevantForType(component, type) ? '1' : '0');
			}
			System.out.println("RELEVANT " + component.getClass().getSimpleName() + " aerodynamic="
					+ component.isAerodynamic() + " " + flags);
		}

		// calculateComponentsForType() on the selected configuration of TestRockets' Estes Alpha III
		Rocket alpha = TestRockets.makeEstesAlphaIII();
		FlightConfiguration configuration = alpha.getSelectedConfiguration();
		for (CADataType type : allTypes) {
			System.out.println("COMPONENTS " + type.getSymbol() + ": "
					+ names(CADataType.calculateComponentsForType(configuration, type)));
		}

		// CAParameters: the default Mach of ServicesForTesting's preferences, and what a clone shares
		Rocket rocket = OpenRocketDocumentFactory.createNewRocket().getRocket();
		CAParameters parameters = new CAParameters(rocket, 0.25);
		System.out.println("PARAMETERS theta=" + parameters.getTheta() + " initialTheta=" + parameters.getInitialTheta()
				+ " aoa=" + parameters.getAOA() + " mach=" + parameters.getMach() + " rollRate="
				+ parameters.getRollRate() + " thetaUnit=" + parameters.getThetaUnit());
		int[] events = { 0 };
		parameters.addListener(new CAParameters.CAParametersListener() {
			@Override
			public void onThetaChanged(double theta) {
				events[0]++;
			}

			@Override
			public void onAOAChanged(double aoa) {
				events[0]++;
			}

			@Override
			public void onMachChanged(double mach) {
				events[0]++;
			}

			@Override
			public void onRollRateChanged(double rollRate) {
				events[0]++;
			}
		});
		CAParameters clone = parameters.clone();
		clone.setMach(0.8);
		clone.setAOA(0.1);
		System.out.println("CLONE original's listener called " + events[0] + " times by two setters of the clone;"
				+ " original mach=" + parameters.getMach() + " clone mach=" + clone.getMach());
		clone.immute();
		System.out.println("CLONE after clone.immute(): original.isMutable()=" + parameters.isMutable());
	}
}

package probe;

import java.lang.reflect.Proxy;
import java.util.ArrayList;
import java.util.IdentityHashMap;
import java.util.List;
import java.util.Map;

import com.google.inject.Guice;

import info.openrocket.core.ServicesForTesting;
import info.openrocket.core.appearance.Appearance;
import info.openrocket.core.appearance.Decal;
import info.openrocket.core.appearance.defaults.DefaultAppearance;
import info.openrocket.core.motor.Manufacturer;
import info.openrocket.core.motor.Motor;
import info.openrocket.core.motor.ThrustCurveMotor;
import info.openrocket.core.plugin.PluginModule;
import info.openrocket.core.rocketcomponent.*;
import info.openrocket.core.startup.Application;
import info.openrocket.core.util.Coordinate;
import info.openrocket.core.util.CoordinateIF;
import info.openrocket.core.util.ORColor;

/**
 * Milestone 5 run 1, part C1: DefaultAppearance.getDefaultAppearance() for one new component of every class QtRocket
 * has (in the order of its ComponentKind) and for thrust curve motors of several manufacturers (and one Motor that is
 * no ThrustCurveMotor), on OpenRocket's core with ServicesForTesting. Headless; no window. Every double in
 * Double.toString and the hex of its bits; "instance" names the first line that returned the same object.
 * tests/core/rocket/DefaultAppearanceTests.cpp pins what it prints by hand.
 */
public final class DefaultAppearanceProbe {

	private static final Map<Appearance, String> FIRST = new IdentityHashMap<>();

	public static void main(String[] args) throws Exception {
		Application.setInjector(Guice.createInjector(new ServicesForTesting(), new PluginModule()));

		System.out.println("== components");
		List<RocketComponent> components = new ArrayList<>();
		components.add(new Rocket());
		components.add(new AxialStage());
		components.add(new ParallelStage());
		components.add(new PodSet());
		components.add(new BodyTube());
		components.add(new Transition());
		components.add(new NoseCone());
		components.add(new TrapezoidFinSet());
		components.add(new EllipticalFinSet());
		components.add(new FreeformFinSet());
		components.add(new TubeFinSet());
		components.add(new LaunchLug());
		components.add(new RailButton());
		components.add(new InnerTube());
		components.add(new TubeCoupler());
		components.add(new EngineBlock());
		components.add(new CenteringRing());
		components.add(new Bulkhead());
		components.add(new MassComponent());
		components.add(new ShockCord());
		components.add(new Parachute());
		components.add(new Streamer());
		for (RocketComponent c : components) {
			print(c.getClass().getSimpleName() + " massive=" + c.isMassive() + " insideColor="
					+ (c instanceof InsideColorComponent), DefaultAppearance.getDefaultAppearance(c));
		}
		System.out.println("Rocket's default is Appearance.MISSING: "
				+ (DefaultAppearance.getDefaultAppearance(new Rocket()) == Appearance.MISSING));
		System.out.println("two nose cones give one instance: "
				+ (DefaultAppearance.getDefaultAppearance(new NoseCone()) == DefaultAppearance
						.getDefaultAppearance(new NoseCone())));

		System.out.println("== motors");
		for (String name : new String[] { "Estes", "ES", "AeroTech", "AT", "Klima", "klima", "Cesaroni", "Quest",
				"Unknown" }) {
			Manufacturer m = Manufacturer.getManufacturer(name);
			ThrustCurveMotor motor = new ThrustCurveMotor.Builder()
					.setManufacturer(m)
					.setDesignation("X6")
					.setMotorType(Motor.Type.SINGLE)
					.setStandardDelays(new double[] { 0 })
					.setDiameter(0.018)
					.setLength(0.07)
					.setTimePoints(new double[] { 0, 1 })
					.setThrustPoints(new double[] { 1, 0 })
					.setCGPoints(new CoordinateIF[] { new Coordinate(0.035, 0, 0, 0.01),
							new Coordinate(0.035, 0, 0, 0.008) })
					.setDigest("digest")
					.build();
			print("ThrustCurveMotor of getManufacturer(\"" + name + "\") (display " + m.getDisplayName()
					+ ", simple " + m.getSimpleName() + ")", DefaultAppearance.getDefaultAppearance(motor));
		}
		Motor other = (Motor) Proxy.newProxyInstance(Motor.class.getClassLoader(), new Class<?>[] { Motor.class },
				(proxy, method, arguments) -> {
					throw new UnsupportedOperationException(method.getName());
				});
		print("a Motor that is no ThrustCurveMotor", DefaultAppearance.getDefaultAppearance(other));
	}

	private static void print(String label, Appearance a) {
		ORColor p = a.getPaint();
		StringBuilder s = new StringBuilder(label).append(": paint=").append(p.getRed()).append(',')
				.append(p.getGreen()).append(',').append(p.getBlue()).append(',').append(p.getAlpha())
				.append(" shine=").append(a.getShine()).append(" (").append(hex(a.getShine())).append(')')
				.append(" opacityAffectsTexture=").append(a.isOpacityAffectsTexture());
		Decal d = a.getTexture();
		if (d == null) {
			s.append(" texture=null");
		} else {
			s.append(" texture=[image '").append(d.getImage().getName()).append("' (")
					.append(d.getImage().getClass().getSimpleName()).append(") offset=").append(uv(d.getOffset()))
					.append(" center=").append(uv(d.getCenter())).append(" scale=").append(uv(d.getScale()))
					.append(" rotation=").append(d.getRotation()).append(" (").append(hex(d.getRotation()))
					.append(") edge=").append(d.getEdgeMode().name()).append(']');
		}
		String first = FIRST.putIfAbsent(a, label + ":");
		s.append(first == null ? " instance=new" : " instance=as " + first.split(":")[0].split(" massive")[0]);
		System.out.println(s);
	}

	private static String uv(CoordinateIF c) {
		return c.getX() + "," + c.getY() + " (" + hex(c.getX()) + "," + hex(c.getY()) + ")";
	}

	private static String hex(double v) {
		return Long.toHexString(Double.doubleToRawLongBits(v));
	}
}

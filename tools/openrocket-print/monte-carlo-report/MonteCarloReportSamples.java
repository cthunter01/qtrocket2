package info.openrocket.core.simulation.montecarlo;

import java.util.Map;

/**
 * A MonteCarloSample made by hand, for the hand-made results of the family monte-carlo-report of
 * tools/openrocket-print (MonteCarloReportHandMade): MonteCarloSample's constructor is package-private, so this
 * class of the generator sits in OpenRocket's package. It is compiled into the generator's own classes; nothing of
 * OpenRocket is changed.
 */
public final class MonteCarloReportSamples {

	private MonteCarloReportSamples() {
	}

	/** The sample of the run {@code runNumber} (0: the nominal one) with these variations. */
	public static MonteCarloSample sample(int runNumber, int simulationSeed,
			Map<MonteCarloParameter, Double> variations) {
		return new MonteCarloSample(runNumber, simulationSeed, variations);
	}
}

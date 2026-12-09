package info.qtrocket.guireference;

import java.lang.reflect.InvocationTargetException;

import javax.swing.SwingUtilities;

/**
 * Runs the tool's work on the event dispatch thread from another thread and waits for it: the scenarios of versions 2
 * to 5 run every step there, but a step of version 5 that waits for OpenRocket's live 3D view (DesignView3D) runs on
 * the tool's own thread and hands each piece of Swing work to the event dispatch thread through this class, so that
 * the view's render thread and the event dispatch thread can do what the step waits for in between.
 */
final class Edt {

	/** Something that runs on the event dispatch thread and may fail. */
	interface Task<T> {
		T run() throws Exception;
	}

	/** An exception of a Task, carried out of invokeAndWait. */
	private static final class Failure extends RuntimeException {
		private static final long serialVersionUID = 1L;
		final Exception exception;

		Failure(Exception exception) {
			super(exception);
			this.exception = exception;
		}
	}

	private Edt() {
	}

	/** Runs @p task on the event dispatch thread and waits for it; its exception is rethrown. */
	static <T> T call(Task<T> task) throws Exception {
		if (SwingUtilities.isEventDispatchThread()) {
			return task.run();
		}
		Object[] result = new Object[1];
		try {
			SwingUtilities.invokeAndWait(() -> {
				try {
					result[0] = task.run();
				} catch (Exception e) {
					throw new Failure(e);
				}
			});
		} catch (InvocationTargetException e) {
			Throwable cause = e.getCause();
			if (cause instanceof Failure failure) {
				throw failure.exception;
			}
			if (cause instanceof Exception exception) {
				throw exception;
			}
			throw new IllegalStateException(cause);
		}
		@SuppressWarnings("unchecked")
		T value = (T) result[0];
		return value;
	}

	/** Lets the event dispatch thread handle everything queued before the call (from another thread). */
	static void flush() throws Exception {
		call(() -> null);
	}
}

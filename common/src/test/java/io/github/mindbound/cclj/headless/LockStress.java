package io.github.mindbound.cclj.headless;

import dan200.computercraft.core.computer.TimeoutState;
import dan200.computercraft.core.lua.ILuaMachine;
import io.github.mindbound.cclj.computer.LuaJITMachine;
import io.github.mindbound.cclj.natives.NativeLibrary;
import io.github.mindbound.cclj.natives.NativeMachine;

import java.nio.file.Path;
import java.util.ArrayList;
import java.util.List;
import java.util.concurrent.CopyOnWriteArrayList;
import java.util.concurrent.ThreadLocalRandom;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicLong;
import java.util.concurrent.locks.LockSupport;
import java.util.concurrent.locks.ReentrantLock;
import java.util.regex.Pattern;

/**
 * The lock stress test of S6a (docs/port-1.21.1/S6a.md section 6.5, D44): {@link LuaJITMachine}'s listener,
 * {@code handleEvent}, {@code close} and {@code printExecutionState} raced on one {@link MachineSpecs.SpecTimeout}
 * for every machine, as CC:T keeps one timeout per computer. A plain main program, like the other headless runners.
 * <p>
 * {@code stress-worker} runs machines one after another, each until its first result that is not {@code OK};
 * {@code stress-monitor} ticks after each 1 ms sleep; {@code stress-close-0} to {@code stress-close-3} close the
 * current machine every 0 to 2 ms; {@code stress-watchdog} prints every thread's stack and halts the JVM with exit
 * code 2 when the monitor or the worker made no progress for 5 s. At the end time the worker is stopped first, while
 * the monitor still sends the soft abort that ends its last {@code while true do end}; then the other threads. Each
 * is joined. {@code closed} is the rarest outcome (a few per second), so a run much shorter than 10 s may see none.
 * <pre>
 *   LockStress [--seconds &lt;n&gt;]      Gradle: ./gradlew :common:lockStress [-PstressSeconds=&lt;n&gt;]
 * </pre>
 * The natives are loaded from {@code -Dccluajit.nativeDir} (default {@code <java.io.tmpdir>/ccluajit-natives}).
 * Exit: 0 every check passed; 1 a check failed; 2 the watchdog fired; 3 the natives could not be loaded.
 */
public final class LockStress {
    /** Each unit a bounded loop and a yield; the third one never yields, so only an abort or close() ends it. */
    static final String BIOS = """
        local unit = 0
        while true do
          unit = unit + 1
          if unit % 3 == 0 then while true do end end
          local n = 0
          for i = 1, 1e4 do n = n + i end
          coroutine.yield()
        end
        """;
    static final int CLOSERS = 4;
    static final String[] OUTCOMES = { "OK", "TIMEOUT", "error " + MachineSpecs.TOO_LONG, "closed" };
    /** The soft abort always has the bios's position (D38), so an internal error that quotes the text does not pass. */
    static final Pattern SOFT_ABORT = Pattern.compile("bios\\.lua:\\d+: " + MachineSpecs.TOO_LONG);
    static final long STALL_NANOS = TimeUnit.SECONDS.toNanos(5);
    /**
     * Windows parks for whole timer ticks, so the closers would all wake on the same tick, and the worker would fall
     * into step with them: a closer yields through the last millisecond of its wait there instead.
     */
    static final long SPIN_NANOS = System.getProperty("os.name", "").startsWith("Windows")
        ? TimeUnit.MILLISECONDS.toNanos(1) : 0;

    private static final List<String> throwables = new CopyOnWriteArrayList<>();
    /** Read by the watchdog. */
    private static final AtomicLong ticks = new AtomicLong(), units = new AtomicLong();
    private static volatile boolean workerStop, stop;
    private static volatile ILuaMachine current;
    // Each written by one stress thread only, and read by main after the join.
    private static final long[] outcomes = new long[OUTCOMES.length], closes = new long[CLOSERS];
    private static final List<String> unexpected = new ArrayList<>();
    private static long machines, unexpectedCount, prints, maxGapNanos;

    private LockStress() {
    }

    @FunctionalInterface
    interface Loop {
        void run() throws Exception;
    }

    /** Starts a daemon thread (a main that throws still ends the JVM) that records anything {@code body} throws. */
    static Thread start(String name, Loop body) {
        Thread t = new Thread(() -> {
            try {
                body.run();
            } catch (Throwable x) {
                throwables.add(name + ": " + x);
                x.printStackTrace(System.out);
            }
        }, name);
        t.setDaemon(true);
        t.start();
        return t;
    }

    static void worker(MachineSpecs.Env env, ReentrantLock computerLock) throws Exception {
        while (!workerStop) {
            ILuaMachine m = env.create(LuaJITMachine::new, BIOS);
            current = m;
            machines++;
            try {
                while (unit(env, m, computerLock)) {
                    // the next unit
                }
            } finally {
                m.close();
            }
        }
    }

    /** One work unit, timed as CC:T times it (F10); true if the result was {@code OK}. */
    static boolean unit(MachineSpecs.Env env, ILuaMachine m, ReentrantLock computerLock) {
        MachineSpecs.Step s;
        env.timeout.startTimer(TimeoutState.TIMEOUT);
        env.timeout.setRemainingTime(TimeoutState.TIMEOUT);
        try {
            s = MachineSpecs.step(m.handleEvent(null, null));
        } catch (RuntimeException e) {   // only the closed one passes; any other is an unexpected result
            s = new MachineSpecs.Step("throws", e.toString());
        } finally {
            computerLock.lock();   // CT:379-380, :792-793: afterWork resets the timeout under computerLock
            try {
                env.timeout.reset();
            } finally {
                computerLock.unlock();
            }
        }
        units.incrementAndGet();
        int k = switch (s.kind()) {
            case "OK" -> 0;
            case "TIMEOUT" -> 1;
            case "error" -> SOFT_ABORT.matcher(s.line(0)).matches() ? 2 : -1;
            case "throws" -> s.message().equals(MachineSpecs.CLOSED) ? 3 : -1;
            default -> -1;
        };
        if (k >= 0) {
            outcomes[k]++;
        } else {
            unexpectedCount++;
            if (unexpected.size() < 10) unexpected.add(s.show());
        }
        return k == 0;
    }

    static void monitor(MachineSpecs.Env env) throws InterruptedException {
        long last = System.nanoTime();
        for (long tick = 1; !stop; tick++) {
            Thread.sleep(1);
            long now = System.nanoTime();
            maxGapNanos = Math.max(maxGapNanos, now - last);
            last = now;
            env.timeout.setRemainingTime(-1);
            env.timeout.refresh();
            if (tick % 5 == 0) env.timeout.reset();   // as workerFinished does: without computerLock
            if (tick % 97 == 0) env.timeout.hardAbort();
            if (tick % 50 == 0) {
                ILuaMachine m = current;
                if (m != null) {
                    m.printExecutionState(new StringBuilder());
                    prints++;
                }
            }
            ticks.incrementAndGet();
        }
    }

    static void closer(int i) {
        while (!stop) {
            long until = System.nanoTime() + ThreadLocalRandom.current().nextLong(TimeUnit.MILLISECONDS.toNanos(2) + 1);
            for (long left; (left = until - System.nanoTime()) > 0; ) {
                if (left > SPIN_NANOS) LockSupport.parkNanos(left - SPIN_NANOS);
                else Thread.yield();
            }
            ILuaMachine m = current;
            if (m != null) {
                m.close();
                closes[i]++;
            }
        }
    }

    static void watchdog() throws InterruptedException {
        long t = ticks.get(), u = units.get(), tAt = System.nanoTime(), uAt = tAt;
        while (!stop) {
            Thread.sleep(1000);
            long now = System.nanoTime(), t2 = ticks.get(), u2 = units.get();
            if (t2 != t) {
                t = t2;
                tAt = now;
            }
            if (u2 != u) {
                u = u2;
                uAt = now;
            }
            if (now - tAt >= STALL_NANOS || now - uAt >= STALL_NANOS) {
                MachineSpecs.haltWithStacks("lockStress: no progress for 5 s (monitor ticks " + t2 + ", worker units "
                    + u2 + "); halting");
            }
        }
    }

    public static void main(String[] args) throws Exception {
        long seconds = 60;
        for (int i = 0; i < args.length; i++) {
            if (args[i].equals("--seconds") && i + 1 < args.length) seconds = Long.parseLong(args[++i]);
            else throw new IllegalArgumentException("usage: LockStress [--seconds <n>]");
        }
        if (seconds < 1) throw new IllegalArgumentException("LockStress: --seconds must be at least 1");
        System.out.println("lockStress: java " + System.getProperty("java.version") + " on "
            + System.getProperty("os.name") + " " + System.getProperty("os.arch") + ", CC:T "
            + HeadlessRunner.CCT_VERSION + ", " + seconds + " s");

        String dir = System.getProperty("ccluajit.nativeDir");
        Path cache = dir != null ? Path.of(dir) : Path.of(System.getProperty("java.io.tmpdir"), "ccluajit-natives");
        try {
            System.out.println("natives: " + NativeLibrary.ensureLoaded(cache));
        } catch (Exception | LinkageError e) {
            System.out.println("lockStress: the natives could not be loaded: " + e);
            System.exit(3);
        }

        MachineSpecs.Env env = new MachineSpecs.Env();
        ReentrantLock computerLock = new ReentrantLock();   // stands for ComputerThread's computerLock
        long start = System.nanoTime();
        Thread worker = start("stress-worker", () -> worker(env, computerLock));
        List<Thread> others = new ArrayList<>();
        others.add(start("stress-monitor", () -> monitor(env)));
        for (int i = 0; i < CLOSERS; i++) {
            int k = i;
            others.add(start("stress-close-" + i, () -> closer(k)));
        }
        others.add(start("stress-watchdog", LockStress::watchdog));
        List<Thread> all = new ArrayList<>(others);
        all.add(0, worker);

        TimeUnit.NANOSECONDS.sleep(start + TimeUnit.SECONDS.toNanos(seconds) - System.nanoTime());
        List<String> problems = new ArrayList<>();
        for (Thread t : all) if (!t.isAlive()) problems.add(t.getName() + " ended before it was stopped");
        workerStop = true;
        worker.join(10_000);   // the watchdog still guards this join
        stop = true;
        for (Thread t : others) t.join(5_000);
        double runS = (System.nanoTime() - start) / 1e9;
        for (Thread t : all) if (t.isAlive()) problems.add(t.getName() + " did not end after it was stopped");

        StringBuilder counts = new StringBuilder();
        for (int i = 0; i < OUTCOMES.length; i++) {
            counts.append(i == 0 ? "" : ", ").append(OUTCOMES[i]).append(' ').append(outcomes[i]);
            if (outcomes[i] == 0) problems.add("no result " + OUTCOMES[i]);
        }
        System.out.printf("lockStress: %.1f s; %d machines, %d units: %s; unexpected %d%n", runS, machines,
            units.get(), counts, unexpectedCount);
        for (String u : unexpected) System.out.println("  unexpected: " + u);
        if (unexpectedCount > 0) problems.add(unexpectedCount + " unexpected result(s)");
        if (machines < 100) problems.add("only " + machines + " machines");
        System.out.printf("lockStress: monitor %d ticks, longest gap %.3f ms; %d printExecutionState calls%n",
            ticks.get(), maxGapNanos / 1e6, prints);
        StringBuilder closed = new StringBuilder();
        for (int i = 0; i < CLOSERS; i++) {
            closed.append(i == 0 ? "" : ", ").append("stress-close-").append(i).append(' ').append(closes[i]);
            if (closes[i] < seconds) problems.add("stress-close-" + i + " made " + closes[i] + " close() calls");
        }
        System.out.println("lockStress: close() calls: " + closed);
        for (String t : throwables) problems.add("thrown on " + t);
        int live = NativeMachine.live(), leaked = NativeMachine.leaked();
        System.out.println("lockStress: native machines live " + live + ", leaked " + leaked);
        if (live != 0 || leaked != 0) problems.add("native machines live " + live + ", leaked " + leaked);

        for (String p : problems) System.out.println("problem: " + p);
        System.out.println("lockStress: " + (problems.isEmpty() ? "passed" : "FAILED, " + problems.size()
            + " problem(s)"));
        System.out.flush();
        System.exit(problems.isEmpty() ? 0 : 1);
    }
}

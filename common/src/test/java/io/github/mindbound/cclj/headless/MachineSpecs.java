package io.github.mindbound.cclj.headless;

import dan200.computercraft.api.filesystem.Mount;
import dan200.computercraft.api.filesystem.WritableMount;
import dan200.computercraft.api.lua.ILuaAPI;
import dan200.computercraft.api.lua.LuaException;
import dan200.computercraft.api.lua.LuaFunction;
import dan200.computercraft.core.ComputerContext;
import dan200.computercraft.core.apis.IAPIEnvironment;
import dan200.computercraft.core.apis.TermAPI;
import dan200.computercraft.core.asm.LuaMethodSupplier;
import dan200.computercraft.core.computer.Computer;
import dan200.computercraft.core.computer.ComputerEnvironment;
import dan200.computercraft.core.computer.GlobalEnvironment;
import dan200.computercraft.core.computer.TimeoutState;
import dan200.computercraft.core.computer.computerthread.ManagedTimeoutState;
import dan200.computercraft.core.computer.mainthread.MainThread;
import dan200.computercraft.core.filesystem.MemoryMount;
import dan200.computercraft.core.lua.CobaltLuaMachine;
import dan200.computercraft.core.lua.ILuaMachine;
import dan200.computercraft.core.lua.MachineEnvironment;
import dan200.computercraft.core.lua.MachineException;
import dan200.computercraft.core.lua.MachineResult;
import dan200.computercraft.core.methods.LuaMethod;
import dan200.computercraft.core.methods.MethodSupplier;
import dan200.computercraft.core.metrics.MetricsObserver;
import dan200.computercraft.core.terminal.Terminal;
import io.github.mindbound.cclj.computer.LogFormatChecks;
import io.github.mindbound.cclj.computer.LuaJITMachine;
import io.github.mindbound.cclj.natives.NativeLibrary;
import io.github.mindbound.cclj.natives.NativeMachine;

import java.io.ByteArrayInputStream;
import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.io.PrintStream;
import java.lang.reflect.Proxy;
import java.math.BigDecimal;
import java.nio.ByteBuffer;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.HashSet;
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.concurrent.BlockingQueue;
import java.util.concurrent.Callable;
import java.util.concurrent.CopyOnWriteArrayList;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.Executors;
import java.util.concurrent.LinkedBlockingQueue;
import java.util.concurrent.ScheduledExecutorService;
import java.util.concurrent.ScheduledFuture;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.TimeoutException;
import java.util.concurrent.atomic.AtomicInteger;
import java.util.concurrent.atomic.AtomicReference;
import java.util.function.BiPredicate;
import java.util.function.Consumer;
import java.util.function.Function;
import java.util.regex.Pattern;
import java.util.stream.Collectors;
import java.util.stream.IntStream;

/**
 * Tier 2 (docs/port-1.21.1/M1.md section 3.15, and docs/port-1.21.1/S2.md section 6.3 for events): the CC:T
 * machine contract, for {@link LuaJITMachine}, mostly as a differential against {@link CobaltLuaMachine}. A plain
 * main program, like the other headless runners.
 * <p>
 * <b>Direct environment (Option A).</b> Each scenario builds a {@link MachineEnvironment} by hand: an
 * {@code ILuaContext} whose {@code issueMainThreadTask} throws, {@link MetricsObserver#discard()}, a
 * {@link SpecTimeout} (a {@link ManagedTimeoutState} that never pauses), the APIs {@code term} ({@link TermAPI} on a
 * 51x19 terminal) and {@code t} ({@link SpecAPI}), and no generic methods. Before each {@code handleEvent} it calls
 * {@code startTimer(TIMEOUT)} and {@code setRemainingTime(TIMEOUT)}, and {@code reset()} after it, as CC:T does (F10,
 * docs/port-1.21.1/S6a.md section 6.3). The abort scenarios (S6a) set the timeout's flags from a host call
 * ({@code t.soft()}, {@code t.hard()}, {@code t.silentHard()}), from a {@link Trigger}, timed from {@code t.gate()},
 * {@code t.mark()} or the step, or from the test thread, also before the machine is constructed. The scenario runs
 * on both machines (LuaJIT only where marked; for a planned deviation, Cobalt runs too and is printed, not
 * compared). For LuaJIT it checks the expected result; then it compares the two runs: the kind of each
 * {@code handleEvent} result, the first line of its message, the {@code MachineException} text and terminal line 0.
 * An error result from an uncaught Lua error must have {@code stack traceback:} as its second line on both machines
 * (D7, F21). Every difference must be on the scenario's allow-list, with a reason.
 * <p>
 * <b>Through {@code Computer} (Option B).</b> A real {@link ComputerContext} with two computer threads, an empty
 * {@link MemoryMount} as ROM and as root, and a factory that records what the machine does, also the thread of each
 * {@code close()} and whether {@code handleEvent} was running then: B1 an error bios, B2 a bios that does not
 * compile (and can be retried), B4 three queued events reach the bios in order, B5 and B6 a loop that catches the
 * soft abort reaches CC:T's real hard abort (P4, D43; B6 holds the worker in a host call until the Monitor's
 * {@code close()}), B3 the context closes.
 * <p>
 * Each scenario has a watchdog (10 s; 180 s for Option B), which prints every thread's stack and ends the JVM with
 * {@code Runtime.halt(2)}: a machine that ignores an abort cannot be stopped. slf4j-simple writes the log to
 * {@code System.err}, which this class tees, so a scenario can count WARN lines.
 * <pre>
 *   MachineSpecs [--report &lt;file.tsv&gt;]      Gradle: ./gradlew :common:machineSpecs
 * </pre>
 * The natives are loaded from {@code -Dccluajit.nativeDir} (default {@code <java.io.tmpdir>/ccluajit-natives}).
 * Exit: 0 every check passed; 1 a check failed; 2 the watchdog fired; 3 the natives could not be loaded.
 */
public final class MachineSpecs {
    static final String HOST = "ComputerCraft " + HeadlessRunner.CCT_VERSION + " (MachineSpecs)";
    static final MethodSupplier<LuaMethod> METHODS = LuaMethodSupplier.create(List.of());
    static final String G1_BIOS = "term.write(\"hi\")\nlocal x = 1\nerror(\"boom\")\n";
    static final Pattern TABLE_NAME = Pattern.compile("^table: [0-9a-f]{8}$");
    /** What a step shows for the IllegalStateException of a closed machine. */
    static final String CLOSED = "java.lang.IllegalStateException: Machine has been closed";
    /**
     * Scenario 40: how the log shows the event name {@code s2esc}, a newline, then 300 {@code x}: escaped, and cut to
     * 256 characters (LuaJITMachine.LOG_NAME_MAX), the last three of them {@code ...}.
     */
    static final String ESC_NAME = "s2esc\\n" + "x".repeat(246) + "...";
    /** e-acute, the euro sign, and a char beyond the BMP (a surrogate pair), for the Latin-1 event scenarios. */
    static final String E_ACUTE = String.valueOf((char) 0xE9), EURO = String.valueOf((char) 0x20AC),
        GRIN = new String(Character.toChars(0x1F600));
    /** The bytes 0 to 255 as {@code show} prints them: {@code 0.1.2...255}. */
    static final String BYTES_0_255 = IntStream.range(0, 256).mapToObj(Integer::toString)
        .collect(Collectors.joining("."));
    /**
     * The Lua helper of the event scenarios (docs/port-1.21.1/S2.md section 6.3): {@code show(...)} gives
     * {@code select('#', ...)}, then each value: {@code nil}, {@code true} or {@code false},
     * {@code s<len>[<bytes joined by .>]} for a string and {@code n<tostring(v)>/<tostring(1/v)>} for a number,
     * all joined by {@code ,}. Event contents reach the comparison through the first line of the final error.
     */
    static final String SHOW = """
        local function show(...)
          local n = select('#', ...)
          local t = {tostring(n)}
          for i = 1, n do
            local v = select(i, ...)
            local k = type(v)
            if k == "string" then
              local b = {}
              for j = 1, #v do b[j] = v:byte(j) end
              t[#t + 1] = "s" .. #v .. "[" .. table.concat(b, ".") .. "]"
            elseif k == "number" then
              t[#t + 1] = "n" .. tostring(v) .. "/" .. tostring(1 / v)
            elseif k == "nil" or k == "boolean" then
              t[#t + 1] = tostring(v)
            else
              t[#t + 1] = k
            end
          end
          return table.concat(t, ",")
        end
        """;

    private static final ScheduledExecutorService WATCHDOG = Executors.newSingleThreadScheduledExecutor(r -> {
        Thread t = new Thread(r, "machineSpecs-watchdog");
        t.setDaemon(true);
        return t;
    });
    private static Tee tee;
    private static int passed, allowed, failed;
    private static final List<String> report = new ArrayList<>();

    private MachineSpecs() {
    }

    // ---- One machine's run of a scenario ----------------------------------------------------------------------------

    /**
     * One {@code handleEvent}: {@code OK}, {@code PAUSE}, {@code TIMEOUT}, {@code GENERIC_ERROR}, {@code error} (with
     * its message) or {@code throws}.
     */
    record Step(String kind, String message) {
        String line(int n) {
            if (message == null) return "";
            String[] lines = message.split("\n", -1);
            return n < lines.length ? lines[n] : "";
        }

        String show() {
            if (message == null) return kind;
            int lines = message.split("\n", -1).length;
            return kind + ": " + esc(line(0)) + (lines > 1 ? " (+" + (lines - 1) + " lines)" : "");
        }
    }

    /** What one machine did in one scenario. */
    static final class Run {
        final String machine;
        String exception;                        // MachineException text of the constructor
        final List<Step> steps = new ArrayList<>();
        String line0 = "";
        int cursorX;
        int marks;
        long eventNanos;                         // time of the last handleEvent
        long runNanos;                           // time of the whole run, for the console
        String log = "";                         // System.err while the scenario ran
        String extra = "";                       // scenario-specific detail for the report
        String warnTag;                          // if set, the report counts the WARN lines that name it
        String fault;                            // set by a scenario body that saw its precondition fail
        final Set<Integer> noTraceback = new HashSet<>();   // steps whose error is not a Lua error (no traceback)

        Run(String machine) {
            this.machine = machine;
        }

        Step last() {
            return steps.isEmpty() ? new Step("none", null) : steps.get(steps.size() - 1);
        }

        String show() {
            StringBuilder b = new StringBuilder();
            if (exception != null) b.append("MachineException: ").append(esc(exception));
            for (Step s : steps) b.append(b.isEmpty() ? "" : "; ").append(s.show());
            b.append(" | line 0 '").append(esc(line0.stripTrailing())).append('\'');
            if (!extra.isEmpty()) b.append(" | ").append(extra);
            if (warnTag != null) b.append(" | ").append(warnings(log, warnTag)).append(" WARN line(s) naming ")
                .append(warnTag);
            return b.toString();
        }
    }

    /** The timeout of one scenario: it never pauses, and {@link #silentHard} aborts it unseen (S6a.md section 6.3). */
    static final class SpecTimeout extends ManagedTimeoutState {
        @Override
        protected boolean shouldPause() {
            return false;
        }

        /**
         * Sets SOFT and HARD as {@code hardAbort()} does, but calls no listener (F18). The flags are TimeoutState's
         * protected fields, which a subclass may write; under the monitor, where the listeners read them (TS:66-68).
         */
        synchronized void silentHard() {
            softAbort = true;
            hardAbort = true;
        }
    }

    /** A machine environment for one scenario (Option A). */
    static final class Env {
        final Terminal terminal = new Terminal(51, 19, false);
        final SpecTimeout timeout = new SpecTimeout();
        final SpecAPI api = new SpecAPI(timeout);
        final MachineEnvironment env;

        Env(ILuaAPI... more) {
            IAPIEnvironment proxy = (IAPIEnvironment) Proxy.newProxyInstance(MachineSpecs.class.getClassLoader(),
                new Class<?>[]{ IAPIEnvironment.class }, (self, method, args) -> switch (method.getName()) {
                    case "getTerminal" -> terminal;
                    case "toString" -> "MachineSpecs.IAPIEnvironment";
                    case "hashCode" -> System.identityHashCode(self);
                    case "equals" -> self == args[0];
                    default -> throw new UnsupportedOperationException("MachineSpecs: IAPIEnvironment."
                        + method.getName());
                });
            List<ILuaAPI> apis = new ArrayList<>(List.of(new TermAPI(proxy), api));
            apis.addAll(List.of(more));
            env = new MachineEnvironment(task -> {
                throw new LuaException("MachineSpecs: no main thread");
            }, MetricsObserver.discard(), timeout, apis, METHODS, HOST);
        }

        ILuaMachine create(ILuaMachine.Factory factory, String bios) throws IOException, MachineException {
            ILuaMachine m = factory.create(env, new ByteArrayInputStream(bios.getBytes(StandardCharsets.ISO_8859_1)));
            api.machine = m;
            return m;
        }

        /**
         * One {@code handleEvent(null, null)}, timed, between the timer calls CC:T makes before each work unit and
         * the {@code reset()} it makes after it.
         */
        Step event(ILuaMachine m, Run r) {
            return event(m, r, null, null);
        }

        /** One {@code handleEvent(name, args)}, as {@link #event(ILuaMachine, Run)} does it. */
        Step event(ILuaMachine m, Run r, String name, Object[] args) {
            timeout.startTimer(TimeoutState.TIMEOUT);
            timeout.setRemainingTime(TimeoutState.TIMEOUT);
            long t0 = System.nanoTime();
            try {
                return step(m.handleEvent(name, args));
            } catch (RuntimeException e) {
                return new Step("throws", e.toString());
            } finally {
                r.eventNanos = System.nanoTime() - t0;
                timeout.reset();   // CT:792-793: without it, a soft abort could not come again in a later step
            }
        }

        void finish(Run r) {
            r.line0 = terminal.getLine(0).toString();
            r.cursorX = terminal.getCursorX();
            r.marks = api.marks.get();
        }
    }

    static Step step(MachineResult res) {
        if (res == null) return new Step("null", null);
        if (res == MachineResult.OK) return new Step("OK", null);
        if (res == MachineResult.PAUSE) return new Step("PAUSE", null);
        if (res == MachineResult.TIMEOUT) return new Step("TIMEOUT", null);
        if (res == MachineResult.GENERIC_ERROR) return new Step("GENERIC_ERROR", null);
        if (res.isError()) return new Step("error", res.getMessage());
        return new Step(res.isPause() ? "pause?" : "ok?", res.getMessage());
    }

    /** The usual run: create, up to {@code events} handleEvent calls (stopping after the first not OK), close. */
    static Run run(String machine, ILuaMachine.Factory factory, String bios, int events) throws IOException {
        Env e = new Env();
        Run r = new Run(machine);
        ILuaMachine m;
        try {
            m = e.create(factory, bios);
        } catch (MachineException x) {
            r.exception = x.getMessage();
            e.finish(r);
            return r;
        }
        try {
            for (int i = 0; i < events; i++) {
                Step s = e.event(m, r);
                r.steps.add(s);
                if (!s.kind().equals("OK")) break;
            }
        } finally {
            m.close();
        }
        e.finish(r);
        return r;
    }

    // ---- Scenarios --------------------------------------------------------------------------------------------------

    @FunctionalInterface
    interface Body {
        Run run(String machine, ILuaMachine.Factory factory) throws Exception;
    }

    /** A difference from Cobalt that is expected, with the reason; {@code accepts} sees the LuaJIT and Cobalt runs. */
    record Allow(String reason, BiPredicate<Run, Run> accepts) {
    }

    /**
     * @param expect    checks the LuaJIT run: null if it is right, else what is wrong
     * @param allow     the allowed difference from Cobalt, or null; unused for a LuaJIT-only scenario
     * @param deviation the planned deviation of a LuaJIT-only scenario (S6a.md section 2.2): the first line Cobalt is
     *                  expected to give. Cobalt then runs too, and its run is printed, never compared. Null: no
     *                  Cobalt run
     */
    record Scenario(String id, String name, boolean luajitOnly, Body body, Function<Run, String> expect, Allow allow,
                    String deviation) {
        Scenario(String id, String name, boolean luajitOnly, Body body, Function<Run, String> expect, Allow allow) {
            this(id, name, luajitOnly, body, expect, allow, null);
        }
    }

    static Body bios(String bios) {
        return (machine, factory) -> run(machine, factory, bios, 1);
    }

    /** The last step is an error whose first line is {@code expected}. */
    static Function<Run, String> errorLine(String expected) {
        return r -> {
            if (r.exception != null) return "MachineException: " + esc(r.exception);
            Step s = r.last();
            if (!s.kind().equals("error")) return "expected an error, got " + s.show();
            return s.line(0).equals(expected) ? null : "first line '" + esc(s.line(0)) + "', expected '"
                + esc(expected) + "'";
        };
    }

    static Function<Run, String> errorMatches(Pattern p) {
        return r -> {
            if (r.exception != null) return "MachineException: " + esc(r.exception);
            Step s = r.last();
            if (!s.kind().equals("error")) return "expected an error, got " + s.show();
            return p.matcher(s.line(0)).find() ? null : "first line '" + esc(s.line(0)) + "' does not match " + p;
        };
    }

    static Function<Run, String> both(Function<Run, String> a, Function<Run, String> b) {
        return r -> {
            String x = a.apply(r);
            return x != null ? x : b.apply(r);
        };
    }

    static Function<Run, String> line0Starts(String prefix) {
        return r -> r.line0.startsWith(prefix) ? null : "terminal line 0 '" + esc(r.line0.stripTrailing())
            + "', expected it to start with '" + esc(prefix) + "'";
    }

    /** Allows a difference only in the first line of the last step, when {@code ok(luajitLine, cobaltLine)}. */
    static Allow lastLine(String reason, BiPredicate<String, String> ok) {
        return new Allow(reason, (lj, co) -> differ(lj, co, true) == null && ok.test(lj.last().line(0),
            co.last().line(0)));
    }

    static List<Scenario> scenarios() {
        List<Scenario> l = new ArrayList<>();
        l.add(new Scenario("1", "g1", false, MachineSpecs::g1, MachineSpecs::g1Expect, null));
        l.add(new Scenario("2", "yield", false, (m, f) -> run(m, f,
            "term.write(\"S1 hello\")\ncoroutine.yield()\nerror(\"after\", 0)\n", 2), both(r -> r.steps.size() == 2
            && r.steps.get(0).kind().equals("OK") ? null : "expected OK then an error: " + r.show(),
            both(errorLine("after"), line0Starts("S1 hello"))), null));
        l.add(new Scenario("3", "returns", false, bios("term.write(\"x\")\n"),
            r -> r.last().kind().equals("GENERIC_ERROR") ? null : "expected GENERIC_ERROR, got " + r.show(), null));
        l.add(new Scenario("4", "bad_arg", false, bios("term.setCursorPos(\"x\")\n"),
            errorLine("bios.lua:1: bad argument #1 (number expected, got string)"), null));
        l.add(new Scenario("5a", "levels: t.lvl(0)", false, bios("t.lvl(0)\n"), errorLine("lvl0"), null));
        l.add(new Scenario("5b", "levels: t.lvl(1)", false, bios("t.lvl(1)\n"), errorLine("bios.lua:1: lvl1"), null));
        l.add(new Scenario("5c", "levels: t.lvl(2)", false, bios("local function f() t.lvl(2) end\nf()\n"),
            errorLine("bios.lua:2: lvl2"), null));
        l.add(new Scenario("5d", "levels: t.lvl(3)", false,
            bios("local function g() t.lvl(3) end\nlocal function f() g() end\nf()\n"),
            errorLine("bios.lua:3: lvl3"), null));
        l.add(new Scenario("5e", "levels: t.lvl(-1)", false, bios("t.lvl(-1)\n"), errorLine("lvl-1"), null));
        l.add(new Scenario("5f", "levels: t.nullmsg()", false, bios("t.nullmsg()\n"), errorLine("nil"), null));
        l.add(new Scenario("6", "java_exception", false, bios("t.boom()\n"),
            errorLine("Java Exception Thrown: java.lang.RuntimeException: kaboom"), null));
        l.add(new Scenario("7", "pcall_continue", false, bios("local ok, e = pcall(term.setCursorPos, \"x\")\n"
            + "term.write(\"after\")\nerror(tostring(ok) .. \"|\" .. e, 0)\n"),
            both(errorLine("false|bad argument #1 (number expected, got string)"), line0Starts("after")),
            lastLine("F5: luaL_where adds no position for a C function called by pcall; Cobalt adds bios.lua:1: "
                + "(decided in S3)", (lj, co) -> co.equals(lj.replace("false|", "false|bios.lua:1: ")))));
        l.add(new Scenario("8", "results", false,
            bios("term.setCursorPos(3, 4)\nlocal x, y = term.getCursorPos()\nerror(x .. \",\" .. y, 0)\n"),
            errorLine("3,4"), null));
        l.add(new Scenario("9", "latin1", false, bios("local s = t.str()\nlocal e = t.echo(\"\\255\\0\\128\")\n"
            + "term.write(\"\\233\\128\")\n"
            + "error(#s .. \":\" .. table.concat({s:byte(1, -1)}, \",\") .. \"|\"\n"
            + "  .. (e == \"\\255\\0\\128\" and \"same\" or \"changed\"), 0)\n"),
            both(errorLine("4:233,63,63,63|same"), line0Starts("\u00e9\u0080")), null));
        l.add(new Scenario("10", "coerce", false, bios("error(t.coerce(1, 1.5, nil, 1e100, 0/0, -0.0, 2^53), 0)\n"),
            errorLine("1|1.5|nil|1.0E100|NaN|0|9.007199254740992E15"),
            lastLine("F7: ObjectArguments.getStringCoerced uses Double.toString for 1e100, NaN and 2^53; Cobalt "
                + "formats them as Lua does (S3 replaces IArguments)", (lj, co) -> {
                String[] a = lj.split("\\|", -1), b = co.split("\\|", -1);
                if (a.length != b.length) return false;
                for (int i = 0; i < a.length; i++) if (i != 3 && i != 4 && i != 6 && !a[i].equals(b[i])) return false;
                return true;
            })));
        l.add(new Scenario("11", "weird", false, (m, f) -> {
            Run r = run(m, f, "local a = t.weird()\nlocal b = t.weird()\n"
                + "error(tostring(a) .. \"|\" .. tostring(b), 0)\n", 1);
            r.warnTag = "SpecAPI$Weird";
            return r;
        }, both(errorLine("nil|nil"), r -> warnings(r.log, "SpecAPI$Weird") == 1 ? null
            : "expected one WARN for the two calls (D9), got " + warnings(r.log, "SpecAPI$Weird")), null));
        l.add(new Scenario("12a", "error_values: nil", false, bios("error(nil)\n"), errorLine("nil"), null));
        l.add(new Scenario("12b", "error_values: true", false, bios("error(true)\n"), errorLine("true"), null));
        l.add(new Scenario("12c", "error_values: {}", false, bios("error({})\n"), errorMatches(TABLE_NAME),
            lastLine("a table's name holds its identity, which differs per run",
                (lj, co) -> co.startsWith("table: "))));
        l.add(new Scenario("12d", "error_values: 42", false, bios("error(42)\n"), errorLine("bios.lua:1: 42"),
            lastLine("F6 (P13): LuaJIT's error adds a position to a number, which lua_isstring accepts; Cobalt "
                + "does not", (lj, co) -> co.equals("42"))));
        l.add(new Scenario("13", "no_tostring", false, (m, f) -> {
            Run r = run(m, f, "error(setmetatable({}, {__tostring = function() t.mark() return \"x\" end}))\n", 1);
            r.extra = "mark() called " + r.marks + " time(s)";
            return r;
        }, both(errorMatches(Pattern.compile("^table: ")), r -> r.marks == 0 ? null : "__tostring ran " + r.marks
            + " time(s)"), lastLine("a table's name holds its identity, which differs per run",
            (lj, co) -> co.startsWith("table: "))));
        l.add(new Scenario("14", "syntax", false, bios("x = = 1\n"), r -> "bios.lua:1: unexpected symbol near '='"
            .equals(r.exception) ? null : "expected that MachineException, got " + r.show(), null));
        // M1.md expected Cobalt's wording to differ; both say "attempt to load a binary chunk".
        l.add(new Scenario("15", "binary", false, bios("\u001bLJ\u0002\u0000return 1\n"),
            r -> r.exception != null && r.exception.contains("binary chunk") ? null
                : "expected a MachineException about a binary chunk, got " + r.show(), null));
        l.add(new Scenario("16", "table_arg", true, bios("term.write({})\n"), r -> {
            String x = errorMatches(Pattern.compile("^bios\\.lua:1: ")).apply(r);
            if (x != null) return x;
            return r.last().line(0).contains("tables are not supported yet") ? null : "first line " + r.last().show();
        }, null));
        l.add(new Scenario("17", "environment", true, bios("local found = {}\n"
            + "for _, n in ipairs({\"io\", \"os\", \"package\", \"require\", \"dofile\", \"loadfile\",\n"
            + "  \"collectgarbage\",\"gcinfo\", \"newproxy\", \"print\", \"jit\", \"debug\", \"bit\", \"module\"}) do\n"
            + "  if _G[n] ~= nil then found[#found + 1] = n end\nend\n"
            + "if string.dump ~= nil then found[#found + 1] = \"string.dump\" end\n"
            + "error(\"[\" .. table.concat(found, \" \") .. \"]\", 0)\n"), errorLine("[]"), null));
        l.add(new Scenario("18", "oom", true, bios("local ok, e = pcall(string.rep, \"x\", 100 * 1024 * 1024)\n"
            + "error(tostring(ok) .. \" \" .. tostring(e) .. \" \" .. t.echo(\"alive\"), 0)\n"),
            errorLine("false not enough memory alive"), null));
        l.add(new Scenario("19", "close_while_running", true, MachineSpecs::closeWhileRunning,
            r -> r.fault != null ? r.fault : r.last().kind().equals("TIMEOUT") ? null
                : "expected TIMEOUT, got " + r.show(), null));
        l.add(new Scenario("20", "reentry", true, bios("t.reenter()\n"),
            errorLine("Java Exception Thrown: java.lang.IllegalStateException: Machine is already running"), null));
        l.add(new Scenario("21", "churn", true, MachineSpecs::churn,
            r -> r.extra.startsWith("200 of 200 ") ? null : r.extra, null));
        l.add(new Scenario("22", "many_calls", true, (m, f) -> {
            Run r = run(m, f, "for i = 1, 100000 do t.nop() end\nerror(\"done\", 0)\n", 1);
            r.extra = String.format("%.0f ns per call (100,000 calls, one resume)", r.eventNanos / 1e5);
            return r;
        }, errorLine("done"), null));
        // 23: an event after a YIELD (S2). In S1 it checked the refusal of events; it is differential now.
        l.add(new Scenario("23", "event", false, events("error(show(coroutine.yield()), 0)\n", true,
            x -> x.step("char", new Object[]{"a"})), stepsAre("OK", "error: 2,s4[99.104.97.114],s1[97]"), null));
        // 24-28: LuaJITMachine's own branches (S1 step 7: guide findings 1-3 and 7-9, review R3 and R4).
        l.add(new Scenario("24", "yields", true, bios("t.pull()\n"),
            errorLine("CCLuaJIT: pull yields; not supported yet (S5)"), null));
        l.add(new Scenario("25", "s3_results", true, bios("local m = {}\n"
            + "for _, f in ipairs({t.tbl, t.buf, t.obj, t.fn}) do local ok, e = pcall(f) m[#m + 1] = e end\n"
            + "error(table.concat(m, \"|\"), 0)\n"),
            errorLine("CCLuaJIT: tables are not supported yet (S3)|CCLuaJIT: ByteBuffer values are not supported "
                + "yet (S3)|CCLuaJIT: obj returned a Lua object; not supported yet (S3)|CCLuaJIT: fn returned a Lua "
                + "object; not supported yet (S3)"), null));
        l.add(new Scenario("26", "log_text", true, MachineSpecs::logText, MachineSpecs::logTextExpect, null));
        l.add(new Scenario("27", "log_failure", true, MachineSpecs::logFailure,
            both(errorLine("false|Java Exception Thrown: java.lang.RuntimeException: kaboom|nil"), r -> r.fault),
            null));
        l.add(new Scenario("28", "constructor_failures", true, MachineSpecs::constructorFailures,
            MachineSpecs::constructorExpect, null));
        eventScenarios(l);
        abortScenarios(l);
        hardScenarios(l);
        return l;
    }

    /** Scenarios 29-49: events (S2, docs/port-1.21.1/S2.md section 6.3). */
    static void eventScenarios(List<Scenario> l) {
        l.add(new Scenario("29", "event_loop", false, (machine, factory) -> {
            ByteBuffer bb = ByteBuffer.wrap(new byte[]{'a', 'b', 'c'});
            Run r = events("""
                local r = {}
                r[1] = show(coroutine.yield("wanted"))
                r[2] = show(coroutine.yield("wanted"))
                for i = 3, 8 do r[i] = show(coroutine.yield()) end
                error(table.concat(r, ";"), 0)
                """, true, x -> {
                x.step("ignored", new Object[]{1});                       // filtered
                x.step("ignored", null);                                  // filtered again: the filter stayed (I9)
                x.step("wanted", null);
                x.step("terminate", null);                                // always passes
                x.step(null, new Object[]{bb, new SpecAPI.EvNullArg()});  // no name: no values, nothing converted
                x.step("x", null);
                x.step("x", new Object[0]);
                x.step("x", new Object[]{null});
                x.step("x", new Object[]{true, null, null});
                x.step("x", new Object[]{bb.position()});                 // the position when this step runs
            }).run(machine, factory);
            r.warnTag = "EvNullArg";
            return r;
        }, both(stepsAre(oks(10, "error: 1,s6[119.97.110.116.101.100];1,s9[116.101.114.109.105.110.97.116.101];0;"
            + "1,s1[120];1,s1[120];2,s1[120],nil;4,s1[120],true,nil,nil;2,s1[120],n0/inf")),
            r -> warnings(r.log, "EvNullArg") == 0 ? null : "a WARN names EvNullArg: an event without a name "
                + "converted its arguments"), null));
        l.add(new Scenario("30", "number_filters", false, events("""
            local names = {}
            for _, v in ipairs({5, 0.1 + 0.2, 1e14, 1e15, 2^53, -0.0, 0/0, 1/0, -1/0, 391.786041259765625}) do
              names[#names + 1] = coroutine.yield(v)
            end
            error(table.concat(names, " "), 0)
            """, true, x -> {
            String[][] pairs = {{"5.0", "5"}, {"0.3", "0.30000000000000004"}, {"1e+14", "100000000000000"},
                {"1000000000000000", "1e+15"}, {"9.007199254741e+15", "9007199254740992"}, {"-0", "0"},
                {"NaN", "nan"}, {"Infinity", "inf"}, {"-Infinity", "-inf"},
                {"391.78604125976562", "391.78604125976563"}};   // the last: a 17-digit tie (D34 (c))
            for (String[] p : pairs) {
                x.step(p[0], null);   // a near miss: filtered
                x.step(p[1], null);   // the filter's exact text: delivered
            }
        }), stepsAre(oks(20, "error: 5 0.30000000000000004 100000000000000 1e+15 9007199254740992 0 nan inf -inf "
            + "391.78604125976563")), null));
        l.add(new Scenario("31", "string_filters", false, events("""
            local got = {}
            got[#got + 1] = coroutine.yield("")
            got[#got + 1] = coroutine.yield(true, "x")
            got[#got + 1] = coroutine.yield(nil, "x")
            got[#got + 1] = coroutine.yield({})
            got[#got + 1] = coroutine.yield("\\233")
            got[#got + 1] = coroutine.yield("?")
            got[#got + 1] = coroutine.yield("Key")
            error(table.concat(got, "|"), 0)
            """, true, x -> {
            x.step("x", null);       // filtered by ""
            x.step("", null);
            x.step("y", null);       // after yield(true, "x"): no filter
            x.step("y", null);       // after yield(nil, "x")
            x.step("y", null);       // after yield({})
            x.step(EURO, null);      // filtered by "\233"
            x.step(E_ACUTE, null);
            x.step(EURO, null);      // filtered by "?": the Java strings are compared (F24)
            x.step("?", null);
            x.step("key", null);     // filtered by "Key"
            x.step("Key", null);
        }), stepsAre(oks(11, "error: |y|y|y|" + E_ACUTE + "|?|Key")), null));
        l.add(new Scenario("32", "long_filter", false, events("""
            local n = coroutine.yield(string.rep("f", 65531))
            error(#n .. ":" .. n:sub(1, 9), 0)
            """, true, x -> {
            x.step("x", null);
            x.step("f".repeat(65531), null);
        }), stepsAre("OK", "OK", "error: 65531:fffffffff"), null));
        l.add(new Scenario("33", "long_filter_over", true, events("""
            local n = coroutine.yield(string.rep("f", 65532))
            error(#n .. ":" .. n:sub(1, 9), 0)
            """, true, x -> {
            x.step("f".repeat(65532), null);   // only terminate passes a filter over 65,531 bytes (D26)
            x.step("terminate", null);
        }), stepsAre("OK", "OK", "error: 9:terminate"), null));
        l.add(new Scenario("34", "numbers", false, events("""
            local s = show(coroutine.yield())
            error(s .. "|" .. tostring(1 / t.echo(-0.0)), 0)
            """, true, x -> x.step("nums", new Object[]{-0.0, 0.0, Double.NaN, Double.POSITIVE_INFINITY,
            Double.NEGATIVE_INFINITY, 0.5, 9007199254740992.0, 7, 3000000000L, 0.1f, 391.78604f, (short) 1,
            (byte) -1, new BigDecimal("1.5"), new AtomicInteger(3)})),
            // -0.0 arrives as 0 (D29), so 1/x is inf; the float 391.78604f is the 17-digit tie 391.786041259765625
            // (D34 (c)); the method result -0.0 arrives as 0 too.
            stepsAre("OK", "error: 16,s4[110.117.109.115],n0/inf,n0/inf,nnan/nan,ninf/0,n-inf/0,n0.5/2,"
                + "n9007199254740992/1.1102230246251565e-16,n7/0.14285714285714285,n3000000000/3.3333333333333332e-10,"
                + "n0.10000000149011612/9.99999985098839,n391.78604125976563/0.0025524135489476785,n1/1,n-1/-1,"
                + "n1.5/0.66666666666666663,n3/0.33333333333333331|inf"), null));
        l.add(new Scenario("35", "latin1_events", false, events("error(show(coroutine.yield()), 0)\n", true,
            x -> x.step(E_ACUTE + "v" + EURO, new Object[]{E_ACUTE + EURO + GRIN, allBytes(), new byte[0], ""})),
            stepsAre("OK", "error: 5,s3[233.118.63],s4[233.63.63.63],s256[" + BYTES_0_255 + "],s0[],s0[]"), null));
        l.add(new Scenario("36", "bytebuffer", false, (machine, factory) -> {
            ByteBuffer bb = ByteBuffer.wrap(new byte[]{'a', 'b', 'c'});
            ByteBuffer direct = ByteBuffer.allocateDirect(4).put(new byte[]{'w', 'x', 'y', 'z'}).flip().position(1);
            return events("""
                local a = show(coroutine.yield("p"))
                local b = show(coroutine.yield())
                error(a .. ";" .. b, 0)
                """, true, x -> {
                x.step("q", new Object[]{bb});   // filtered: nothing is read
                int afterQ = bb.position();
                x.step("p", new Object[]{bb, bb, direct});
                x.step("pos", new Object[]{afterQ, bb.position(), direct.position()});
            }).run(machine, factory);
        }, stepsAre("OK", "OK", "OK", "error: 4,s1[112],s3[97.98.99],s0[],s3[120.121.122];4,s3[112.111.115],n0/inf,"
            + "n3/0.33333333333333331,n4/0.25"), null));
        l.add(new Scenario("37", "args_7998", false, events("""
            local function last(...)
              local n = select('#', ...)
              return n .. ":" .. tostring((select(n, ...)))
            end
            error(last(coroutine.yield()), 0)
            """, true, x -> x.step("big", ints(7998))), stepsAre("OK", "error: 7999:7998"), null));
        l.add(new Scenario("38", "args_7999", true, (machine, factory) -> {
            Run r = events("""
                local seen = {}
                while true do
                  local n = select('#', coroutine.yield("s2big"))
                  seen[#seen + 1] = n
                  if n > 2 then error(table.concat(seen, ","), 0) end
                end
                """, true, x -> {
                x.step("s2big", ints(7999));     // dropped: more than 7,998 arguments (D19)
                x.step("other", null);           // filtered: the drop kept the filter
                x.step("s2big", new Object[]{1});
                x.step("s2big", ints(7998));
            }).run(machine, factory);
            r.warnTag = "s2big";
            return r;
        }, both(stepsAre("OK", "OK", "OK", "OK", "error: 2,7999"),
            logCount("WARN", 1, "Event s2big was dropped: it has 7999 arguments, and at most 7998 fit")), null));
        l.add(new Scenario("39", "too_large", true, (machine, factory) -> {
            Run r = events("error(show(coroutine.yield()), 0)\n", true, x -> {
                x.step("s2huge", new Object[]{new byte[16 << 20]});   // dropped: over 16 MiB (D30)
                x.step("s2huge", new Object[]{"ok"});
            }).run(machine, factory);
            r.warnTag = "s2huge";
            return r;
        }, both(stepsAre("OK", "OK", "error: 2,s6[115.50.104.117.103.101],s2[111.107]"),
            logCount("WARN", 1, "Event s2huge was dropped: its record is over 16 MiB")), null));
        l.add(new Scenario("40", "conversion_throws", true, (machine, factory) -> {
            Run r = events("error(show(coroutine.yield()), 0)\n", true, x -> {
                x.step("s2throw", new Object[]{new SpecAPI.EvBoom()});   // dropped: reading it threw (D30)
                // A name from Lua: both WARN lines escape it and cut it to LOG_NAME_MAX (S2.md section 4.5). EvNamed
                // gives the WARN of unsupported(), then EvBoom throws and dropped() logs.
                x.step("s2esc\n" + "x".repeat(300), new Object[]{new SpecAPI.EvNamed(), new SpecAPI.EvBoom()});
                x.step("s2throw", null);
            }).run(machine, factory);
            r.warnTag = "s2throw";
            return r;
        }, both(stepsAre("OK", "OK", "OK", "error: 1,s7[115.50.116.104.114.111.119]"),
            both(logCount("WARN", 1, "Event s2throw was dropped: reading its arguments threw", "boom"),
                both(logCount("WARN", 1, "Event " + ESC_NAME + " was dropped: reading its arguments threw", "boom"),
                    logCount("WARN", 1, "Event " + ESC_NAME + " carries a value of unknown type", "SpecAPI$EvNamed")))),
            null));
        l.add(new Scenario("41", "tables_in_events", true, (machine, factory) -> {
            Run r = events("error(show(coroutine.yield()), 0)\n", true, x -> x.step("t", new Object[]{
                new SpecAPI.EvMap(), new SpecAPI.EvMap(), new SpecAPI.EvList(), new Integer[]{1},
                Collections.emptyMap()})).run(machine, factory);
            r.warnTag = "Event t carries";
            return r;
        }, both(stepsAre("OK", "error: 6,s1[116],nil,nil,nil,nil,nil"), r -> {
            // One WARN per class (D28): EvMap, EvList, Integer[] and Collections$EmptyMap.
            for (String c : List.of("SpecAPI$EvMap", "SpecAPI$EvList", "[Ljava.lang.Integer;", "$EmptyMap")) {
                if (logLines(r.log, "WARN", "Event t carries", "until S3", c) != 1) return "no single WARN for " + c;
            }
            return logLines(r.log, "WARN", "Event t carries") == 4 ? null : "expected 4 WARN lines, got "
                + logLines(r.log, "WARN", "Event t carries");
        }), null));
        l.add(new Scenario("42", "unknown_in_events", false, (machine, factory) -> {
            // SpecAPI.Weird was logged as a method result in scenario 11: events have a WARN set of their own (D28).
            Run r = events("error(show(coroutine.yield()), 0)\n", true, x -> x.step("u", new Object[]{
                new SpecAPI.EvUnseen(), new SpecAPI.EvUnseen(), new SpecAPI.Weird()})).run(machine, factory);
            r.warnTag = "EvUnseen";
            return r;
        }, both(stepsAre("OK", "error: 4,s1[117],nil,nil,nil"), both(logCount("WARN", 1, "EvUnseen", "unknown type"),
            logCount("WARN", 1, "Event u carries a value of unknown type", "SpecAPI$Weird"))), null));
        l.add(new Scenario("43", "method_objects_in_events", true, (machine, factory) -> {
            Run r = events("error(show(coroutine.yield()), 0)\n", true, x -> x.step("m", new Object[]{
                new SpecAPI.EvFn(), new SpecAPI.EvObj(), new SpecAPI.EvDyn()})).run(machine, factory);
            r.warnTag = "Event m carries";
            return r;
        }, both(stepsAre("OK", "error: 4,s1[109],nil,nil,nil"), both(logCount("WARN", 1, "SpecAPI$EvFn", "until S3"),
            both(logCount("WARN", 1, "SpecAPI$EvObj", "until S3"), logCount("WARN", 1, "SpecAPI$EvDyn", "until S3")))),
            null));
        l.add(new Scenario("44", "closed", false, events("coroutine.yield(\"only\")\nerror(\"not reached\", 0)\n", true,
            x -> {
                x.m.close();
                x.step("other", null);   // closed first, before the filter (F24)
                x.step("only", null);
            }), stepsAre("OK", "throws: " + CLOSED, "throws: " + CLOSED), null));
        l.add(new Scenario("45", "first_resume_event", false, events("error(show(...), 0)\n", false,
            x -> x.step("boot", new Object[]{1, null})), stepsAre("error: 3,s4[98.111.111.116],n1/1,nil"), null));
        l.add(new Scenario("46", "push_oom", true, (machine, factory) -> {
            Run r = events("""
                local keep = {}
                for i = 1, 1000 do keep[i] = false end
                for i = 1, 1000 do
                  local ok, s = pcall(string.rep, string.char(65 + i % 26, 65 + math.floor(i / 26) % 26), 524288)
                  if not ok then break end
                  keep[i] = s
                end
                local name = coroutine.yield()
                error("not reached: " .. tostring(name) .. " " .. #keep, 0)
                """, true, x -> x.step("big", new Object[]{new byte[4 << 20]})).run(machine, factory);
            r.noTraceback.add(1);   // the push of the 4 MiB string fails in C, before any Lua code runs
            return r;
        }, stepsAre("OK", "error: not enough memory"), null));
        l.add(new Scenario("47", "first_resume_too_many", true, (machine, factory) -> {
            Run r = events("error(\"not reached\", 0)\n", false, x -> x.step("big", ints(7998))).run(machine, factory);
            r.noTraceback.add(0);   // refused by C before any Lua code runs (D32)
            return r;
        }, both(stepsAre("error: CCLuaJIT internal error: event has too many values"),
            r -> logLines(r.log, "ERROR") == 1 && logLines(r.log, "ERROR", "event has too many values") == 1 ? null
                : "expected exactly 1 ERROR line, about the event, got " + logLines(r.log, "ERROR")), null));
        l.add(new Scenario("48", "close_in_conversion", false, events("while true do coroutine.yield() end\n", true,
            x -> {
                x.step("x", new Object[]{new SpecAPI.EvCloser(x.e.api)});   // closes the machine while converted
                x.step("x", null);
                x.step(null, null);
            }), stepsAre("OK", "TIMEOUT", "throws: " + CLOSED, "throws: " + CLOSED), null));
        l.add(new Scenario("49", "format_ties", false, bios("""
            local out = {}
            for _, v in ipairs({0.5, 2.5, -2.5, 0.125, 4732.625, 696405}) do
              out[#out + 1] = string.format("%.0f %.1f %.2f %.3e %.5g %g", v, v, v, v, v, v)
            end
            local t = 391.786041259765625
            out[#out + 1] = string.format("%.17g %s", t, t)
            out[#out + 1] = string.format("%.0f %.3f %f", 1e-160, -1e-200, 2^-1074)
            error(table.concat(out, "|"), 0)
            """), errorLine("1 0.5 0.50 5.000e-01 0.5 0.5|3 2.5 2.50 2.500e+00 2.5 2.5|-3 -2.5 -2.50 -2.500e+00 -2.5 "
            + "-2.5|0 0.1 0.13 1.250e-01 0.125 0.125|4733 4732.6 4732.63 4.733e+03 4732.6 4732.63|696405 696405.0 "
            + "696405.00 6.964e+05 6.9641e+05 696405|391.78604125976563 391.78604125976563|0 -0.000 0.000000"), null));
        // As scenario 20, with a named event: one that passes the filter reaches the resume, which refuses it. Only a
        // close() turns an IllegalStateException into TIMEOUT (S2.md section 4.5). LuaJIT only, as scenario 20.
        l.add(new Scenario("50", "reentry_event", true, bios("t.reenterEvent()\n"),
            errorLine("Java Exception Thrown: java.lang.IllegalStateException: Machine is already running"), null));
    }

    /** CC:T's abort text (TimeoutState.ABORT_MESSAGE). */
    static final String TOO_LONG = "Too long without yielding";
    /** {@code S} of S6a.md section 6.3: the subject of the pathological patterns. */
    static final String S = "local s = string.rep(\"a\", 1e4)\n";
    /** The usual trigger of the S6a scenarios: SOFT 50 ms after the first {@code t.gate()}. */
    static final Consumer<Trigger> SOFT = t -> t.gate(1, 50, SpecAPI::soft);
    /** SOFT 50 ms after the first {@code t.gate()}, then HARD 50 ms after the first {@code t.mark()}. */
    static final Consumer<Trigger> SOFT_THEN_HARD = t -> t.gate(1, 50, SpecAPI::soft).mark(1, SpecAPI::hard);
    /** HARD 50 ms after the first {@code t.gate()}. */
    static final Consumer<Trigger> HARD = t -> t.gate(1, 50, SpecAPI::hard);
    /**
     * SOFT 20 ms after the first {@code t.gate()}: the parse of scenarios 68 and 68b ends soon after the gate (E-S6.3);
     * scenario 72 as the prototype ran it.
     */
    static final Consumer<Trigger> SOFT_20 = t -> t.gate(1, 20, SpecAPI::soft);

    /** Scenarios 51-60: soft aborts (S6a, docs/port-1.21.1/S6a.md section 6.3). */
    static void abortScenarios(List<Scenario> l) {
        l.add(new Scenario("51", "soft_loop", false, triggered("t.gate()\nwhile true do end\n", 1, SOFT),
            both(errorLine("bios.lua:2: " + TOO_LONG), logCount("WARN", 1, "Top level coroutine errored")), null));
        l.add(new Scenario("52", "soft_in_host_call", false, bios("t.soft()\nlocal x = 1\nerror(\"not raised\", 0)\n"),
            errorLine("bios.lua:2: " + TOO_LONG), null));
        // D37: one soft abort per work unit, so the second pcall(spin) runs on until the hard abort.
        l.add(new Scenario("53", "soft_once", false, triggered("""
            local function spin() while true do end end
            t.gate()
            local ok, e = pcall(spin)
            term.write(tostring(ok) .. "|" .. e)
            t.mark()
            pcall(spin)
            error("not stopped", 0)
            """, 1, SOFT_THEN_HARD), both(stepsAre("TIMEOUT"), line0Is("false|bios.lua:1: " + TOO_LONG)), null));
        // Env.event's reset() after each step makes the next soft abort possible.
        l.add(new Scenario("54", "soft_per_unit", false, triggered("""
            local n = 0
            while true do
              local ok, e = pcall(function() t.gate() while true do end end)
              n = n + 1
              term.setCursorPos(1, 1) term.write(n .. "|" .. e)
              coroutine.yield()
            end
            """, 3, t -> t.gate(1, 50, SpecAPI::soft).gate(2, 50, SpecAPI::soft).gate(3, 50, SpecAPI::soft)),
            both(stepsAre("OK", "OK", "OK"), line0Is("3|bios.lua:3: " + TOO_LONG)), null));
        // 55a-55h: D38, the position of the innermost Lua frame, as Cobalt gives it (F45).
        l.add(new Scenario("55a", "soft_find", false, triggered(S + """
            t.gate()
            local ok, e = pcall(string.find, s, ".-.-.-.-b$")
            error(tostring(ok) .. "|" .. e, 0)
            """, 1, SOFT), errorLine("false|bios.lua:3: " + TOO_LONG), null));
        l.add(new Scenario("55b", "soft_match", false, triggered(S + """
            t.gate()
            local ok, e = pcall(string.match, s, ".-.-.-.-b$")
            error(tostring(ok) .. "|" .. e, 0)
            """, 1, SOFT), errorLine("false|bios.lua:3: " + TOO_LONG), null));
        l.add(new Scenario("55c", "soft_gmatch", false, triggered(S + """
            t.gate()
            local ok, e = pcall(function()
              for x in s:gmatch(".-.-.-.-b$") do end
            end)
            error(tostring(ok) .. "|" .. e, 0)
            """, 1, SOFT), errorLine("false|bios.lua:4: " + TOO_LONG), null));
        l.add(new Scenario("55d", "soft_find_uncaught", false, triggered(S + """
            t.gate()
            string.find(s, ".-.-.-.-b$")
            """, 1, SOFT), errorLine("bios.lua:3: " + TOO_LONG), null));
        l.add(new Scenario("55e", "soft_sort_comparator", false, triggered("""
            t.gate()
            local ok, e = pcall(table.sort, {3, 2, 1}, function(a, b)
              while true do end
            end)
            error(tostring(ok) .. "|" .. e, 0)
            """, 1, SOFT), errorLine("false|bios.lua:3: " + TOO_LONG), null));
        l.add(new Scenario("55f", "soft_builtin", false, triggered("""
            local t2 = {} for i = 1, 3e5 do t2[i] = i end
            t.gate()
            local ok, e = pcall(function()
              while true do table.remove(t2, 1) t2[#t2 + 1] = 0 end
            end)
            error(tostring(ok) .. "|" .. e, 0)
            """, 1, SOFT), errorLine("false|bios.lua:4: " + TOO_LONG), null));
        l.add(new Scenario("55g", "soft_coroutine", false, triggered("""
            local co = coroutine.create(function()
              while true do end
            end)
            t.gate()
            local ok, e = coroutine.resume(co)
            error(tostring(ok) .. "|" .. e .. "|" .. coroutine.status(co), 0)
            """, 1, SOFT), errorLine("false|bios.lua:2: " + TOO_LONG + "|dead"), null));
        l.add(new Scenario("55h", "soft_format_tostring", false, triggered("""
            t.gate()
            local o = setmetatable({}, {__tostring = function()
              while true do end
            end})
            local ok, e = pcall(string.format, "%s", o)
            error(tostring(ok) .. "|" .. tostring(e), 0)
            """, 1, SOFT), errorLine("false|bios.lua:3: " + TOO_LONG), null));
        // 56 and 57: patch 02 runs no xpcall handler for a hook error (F46).
        l.add(new Scenario("56", "soft_xpcall", true, triggered("""
            t.gate()
            local ok, e = xpcall(function()
              while true do end
            end, function(m) return "H:" .. m end)
            error(tostring(ok) .. "|" .. e, 0)
            """, 1, SOFT), errorLine("false|bios.lua:3: " + TOO_LONG), null, "false|H:bios.lua:3: " + TOO_LONG));
        l.add(new Scenario("57", "soft_xpcall_handler_loops", true, triggered("""
            t.gate()
            local ok, e = xpcall(function() error("boom") end, function(m)
              while true do end
            end)
            error(tostring(ok) .. "|" .. tostring(e), 0)
            """, 1, SOFT), errorLine("false|bios.lua:3: " + TOO_LONG), null, "false|error in error handling"));
        // 58 and 59: a soft abort set while no Lua runs is served at the first bytecode of the next step (F41),
        // unless a reset() clears it first.
        String idle = "coroutine.yield()\nt.mark()\nerror(\"ran\", 0)\n";
        l.add(new Scenario("58", "soft_idle", false, script(idle, null, x -> {
            x.step(null, null);
            x.e.api.soft();
            x.step(null, null);
        }), both(stepsAre("OK", "error: bios.lua:2: " + TOO_LONG), marks(0)), null));
        l.add(new Scenario("59", "soft_cleared", false, script(idle, null, x -> {
            x.step(null, null);
            x.e.api.soft();
            x.e.timeout.reset();
            x.step(null, null);
        }), both(stepsAre("OK", "error: ran"), marks(1)), null));
        // D39: the soft abort in the load reader must not leave the hook off, or the hard abort would never come.
        l.add(new Scenario("60", "soft_load_reader", false, triggered("""
            t.gate()
            local f, e = load(function()
              while true do end
            end)
            term.write(tostring(f) .. "|" .. tostring(e))
            t.mark()
            while true do end
            """, 1, SOFT_THEN_HARD), both(stepsAre("TIMEOUT"), line0Is("nil|bios.lua:3: " + TOO_LONG)), null));
    }

    /**
     * Scenarios 61-72: hard aborts, close() while Lua runs, printExecutionState, and the soft aborts in the parser
     * and in C functions (S6a, docs/port-1.21.1/S6a.md section 6.3). Scenario 73 is not in the spec: it checks that
     * close() removes the listener (F44, A12), which no other scenario sees.
     */
    static void hardScenarios(List<Scenario> l) {
        // 61a-61k: the bios of the spec's Cobalt probe (EVIDENCE.md E-S6.3; (k) from the first review's probe).
        Function<Run, String> timeout = stepsAre("TIMEOUT");
        // A13: ST_ABORTED gives TIMEOUT with no log.
        l.add(new Scenario("61a", "hard_loop", false, triggered("t.gate()\nwhile true do end\n", 1, HARD),
            both(timeout, both(logCount("WARN", 0, "LuaJITMachine"), logCount("ERROR", 0, "LuaJITMachine"))), null));
        l.add(new Scenario("61b", "hard_pcall_loop", false, triggered("""
            t.gate()
            while true do pcall(function() while true do end end) end
            """, 1, HARD), timeout, null));
        l.add(new Scenario("61c", "hard_xpcall_loop", false, triggered("""
            t.gate()
            while true do xpcall(function() while true do end end, function() while true do end end) end
            """, 1, HARD), timeout, null));
        l.add(new Scenario("61d", "hard_xpcall_err", false, triggered("""
            t.gate()
            while true do xpcall(function() error("x") end, function() while true do end end) end
            """, 1, HARD), timeout, null));
        l.add(new Scenario("61e", "hard_nested", false, triggered("""
            local function mk(f) return coroutine.create(f) end
            local c3 = mk(function() while true do end end)
            local c2 = mk(function() while true do coroutine.resume(c3) end end)
            local c1 = mk(function() while true do coroutine.resume(c2) end end)
            t.gate()
            while true do coroutine.resume(c1) end
            """, 1, HARD), timeout, null));
        l.add(new Scenario("61f", "hard_find", false, triggered(S + """
            t.gate()
            while true do pcall(string.find, s, ".-.-.-.-b$") end
            """, 1, HARD), timeout, null));
        l.add(new Scenario("61g", "hard_wrap_hot_parent", false, triggered("""
            local w = coroutine.wrap(function() for i = 1, 2e5 do coroutine.yield() end t.gate() while true do end end)
            while true do w() end
            """, 1, HARD), timeout, null));
        l.add(new Scenario("61h", "hard_gsub_wrap", false, triggered("""
            local w = coroutine.wrap(function() t.gate() while true do end end)
            while true do pcall(string.gsub, string.rep("a", 3e6), "a", w) end
            """, 1, HARD), timeout, null));
        l.add(new Scenario("61i", "hard_sort_wrap", false, triggered("""
            local t2 = {} for i = 1, 2e5 do t2[i] = (i * 7919) % 2e5 end
            t.gate()
            while true do pcall(table.sort, t2, coroutine.wrap(function() while true do end end)) end
            """, 1, HARD), timeout, null));
        l.add(new Scenario("61j", "hard_load_reader", false, triggered("""
            t.gate()
            while true do load(function() while true do end end) end
            """, 1, HARD), timeout, null));
        l.add(new Scenario("61k", "hard_format_tostring", false, triggered("""
            t.gate()
            local o = setmetatable({}, {__tostring = function() while true do end end})
            while true do pcall(string.format, "%s", o) end
            """, 1, HARD), timeout, null));
        // D48: the bios of Tier 0 13n's labels_multi. Without the parser poll, the step trips the watchdog (F57).
        l.add(new Scenario("61l", "hard_load_labels", false, triggered("""
            local p = {}
            for i = 1, 65000 do p[i] = "::l" .. i .. ":: do end" end
            local body = "local function f() " .. table.concat(p, " ") .. " end\\n"
            p = nil
            local s = string.rep(body, 8)
            body = nil
            t.gate()
            local f, e = load(s)
            t.mark()
            while true do end
            """, 1, HARD), both(timeout, marks(0)), null));
        // D47: Tier 0 13m's window bios, K = 5. The loop at max - 5 makes no host call, so HARD is timed from the step.
        l.add(new Scenario("61m", "hard_stack_window", true, triggered("""
            local K = 5
            local max, target = 0, math.huge
            local function g() while true do end end
            local function f(n)
              max = n
              if n >= target then
                while true do pcall(g) end
              end
              f(n + 1)
            end
            pcall(f, 1)
            target = max - K
            local ok, e = pcall(f, 1)
            t.mark()
            error(tostring(e), 0)
            """, 1, t -> t.after(500, SpecAPI::hard)), both(timeout, marks(0)), null));
        l.add(new Scenario("62", "hard_in_host_call", false, bios("t.hard()\nt.mark()\nerror(\"not stopped\", 0)\n"),
            both(timeout, marks(0)), null));
        // I18: after the hard abort, the CALL that table.sort re-runs in w must not reach t.mark (F55).
        l.add(new Scenario("62b", "hard_sort_wrap_host", false, bios("""
            local w = coroutine.wrap(function()
              while true do t.mark(t.hard()) end
            end)
            local x = {} for i = 1, 100 do x[i] = i end
            pcall(table.sort, x, w)
            error("not stopped", 0)
            """), both(timeout, marks(0)), null));
        // 63 and 64: a hard abort set while idle ends the next resume at its entry; a filtered event makes no resume,
        // and Env.event's reset() after it clears the abort.
        String want = "coroutine.yield(\"want\")\nt.mark()\nerror(\"ran\", 0)\n";
        l.add(new Scenario("63", "hard_at_entry", false, script(want, null, x -> {
            x.step(null, null);
            x.e.timeout.hardAbort();
            x.step("want", null);
        }), both(stepsAre("OK", "TIMEOUT"), marks(0)), null));
        l.add(new Scenario("64", "hard_at_entry_filtered", false, script(want, null, x -> {
            x.step(null, null);
            x.e.timeout.hardAbort();
            x.step("other", null);
            x.step("want", null);
        }), both(stepsAre("OK", "OK", "error: ran"), marks(1)), null));
        // 65 and 65b: D40, a hard abort that no hook run saw, checked after the resume as Cobalt does.
        l.add(new Scenario("65", "hard_after_yield", false, script("t.silentHard()\ncoroutine.yield()\nt.mark()\n",
            null, x -> {
                x.step(null, null);
                x.step(null, null);
            }), stepsAre("TIMEOUT", "throws: " + CLOSED), null));
        l.add(new Scenario("65b", "hard_after_return", false, bios("t.silentHard()\n"), timeout, null));
        l.add(new Scenario("66", "close_runaway", false, MachineSpecs::closeRunaway, both(r -> r.fault, timeout),
            null));
        l.add(new Scenario("67", "print_state", true, MachineSpecs::printState, both(r -> r.fault, timeout), null));
        // 68 and 68b: D48, a soft abort in the parser; 68b raises it at the load call, where Cobalt's reader names its
        // own line (S6a.md section 2.2).
        l.add(new Scenario("68", "soft_load_string", false, triggered("""
            local src = string.rep("x = 1 ", 2e6)
            t.gate()
            local ok, f = pcall(load, src)
            error(tostring(ok) .. "|" .. tostring(f), 0)
            """, 1, SOFT_20), errorLine("false|bios.lua:3: " + TOO_LONG), null));
        l.add(new Scenario("68b", "soft_load_reader_one", true, triggered("""
            local src = string.rep("x = 1 ", 2e6)
            local done = false
            local function rd()
              if done then return nil end
              done = true
              return src
            end
            t.gate()
            local f, e = load(rd)
            error(tostring(f) .. "|" .. tostring(e), 0)
            """, 1, SOFT_20), errorLine("nil|bios.lua:9: " + TOO_LONG), null, "nil|bios.lua:4: " + TOO_LONG));
        // 69, 70 and 72: planned deviations of the default-comparator sort (F59), a wrap function called from Lua
        // (F60) and a polling C function reached by a tail call (F61).
        l.add(new Scenario("69", "soft_sort_default", true, triggered("""
            local t2 = {} for i = 1, 1e6 do t2[i] = (i * 7919) % 1e6 end
            t.gate()
            local ok, e = pcall(table.sort, t2)
            error(tostring(ok) .. "|" .. tostring(e), 0)
            """, 1, SOFT), errorLine("false|bios.lua:3: " + TOO_LONG), null, "bios.lua:4: " + TOO_LONG));
        l.add(new Scenario("70", "soft_wrap_uncaught", true, triggered("""
            t.gate()
            local w = coroutine.wrap(function()
              while true do end
            end)
            w()
            """, 1, SOFT), errorLine("bios.lua:5: bios.lua:3: " + TOO_LONG), null, "bios.lua:3: " + TOO_LONG));
        // I17: the listener runs inside addListener and sends SOFT|HARD; the entry check gives ABORTED.
        l.add(new Scenario("71", "hard_before_create", false, script("t.mark()\nerror(\"ran\", 0)\n",
            SpecTimeout::hardAbort, x -> x.step(null, null)), both(timeout, marks(0)), null));
        l.add(new Scenario("72", "soft_find_tail", true, triggered("""
            local s = string.rep("a", 3e4)
            local ok, f = pcall(function()
              t.gate()
              return string.find(s, ".-.-.-.-b$")
            end)
            error(tostring(ok) .. "|" .. tostring(f), 0)
            """, 1, SOFT_20), errorLine("false|bios.lua:2: " + TOO_LONG), null, "false|bios.lua:4: " + TOO_LONG));
        // F44, A12: close() removes the one stored listener, so a later hard abort no longer reaches the machine.
        l.add(new Scenario("73", "hard_after_close", true, script("t.block()\n", null, x -> {
            StringBuilder state = new StringBuilder();
            whileBlocked(x, () -> {
                x.m.close();
                x.e.timeout.hardAbort();
                x.m.printExecutionState(state);
            });
            x.r.extra = "after close() and hardAbort(): '" + esc(state.toString()) + "'";
            String expected = "CCLuaJIT machine: closed; abort requested (close) ";
            if (x.r.fault == null && !state.toString().startsWith(expected)) x.r.fault = x.r.extra;
        }), both(r -> r.fault, timeout), null));
    }

    /**
     * Scenario 66: {@code close()} on {@code spec-close} while a loop runs (S6a.md section 2.3 item 13). It must
     * return at once, the step must return within 100 ms of the call, and the resume must have freed the native
     * machine by then.
     */
    static Run closeRunaway(String machine, ILuaMachine.Factory factory) throws Exception {
        long[] at = new long[2];   // close() called, close() returned; read after the join
        AtomicReference<Thread> closer = new AtomicReference<>();
        int live0 = NativeMachine.live(), leaked0 = NativeMachine.leaked();
        return script("t.gate()\nwhile true do end\n", null, x -> {
            x.trigger.gate(1, 50, a -> {
                Thread c = new Thread(() -> {
                    at[0] = System.nanoTime();
                    a.machine.close();
                    at[1] = System.nanoTime();
                }, "spec-close");
                closer.set(c);
                c.start();
            });
            x.step(null, null);
            long end = System.nanoTime();
            int live = NativeMachine.live() - live0, leaked = NativeMachine.leaked() - leaked0;
            Thread c = closer.get();
            if (c == null) {
                x.r.fault = "close() was not called";
                return;
            }
            c.join();
            double closeMs = (at[1] - at[0]) / 1e6, stepMs = (end - at[0]) / 1e6;
            x.r.extra = String.format("close() returned in %.3f ms, the step %.3f ms after the call; live %+d, "
                + "leaked %+d after the step", closeMs, stepMs, live, leaked);
            // stepMs < 0: the step ended before the close(), so the close() interrupted nothing.
            if (closeMs >= 100 || stepMs < 0 || stepMs >= 100 || live != 0 || leaked != 0) x.r.fault = x.r.extra;
        }).run(machine, factory);
    }

    /**
     * Scenario 67 (D41): {@code printExecutionState} from the test thread while {@code t.block()} blocks, before and
     * after {@code hardAbort()}; then the release, and the step ends at the abort.
     */
    static Run printState(String machine, ILuaMachine.Factory factory) throws Exception {
        return script("t.block()\n", null, x -> {
            StringBuilder before = new StringBuilder(), after = new StringBuilder();
            whileBlocked(x, () -> {
                x.m.printExecutionState(before);
                x.e.timeout.hardAbort();
                x.m.printExecutionState(after);
            });
            x.r.extra = "before '" + esc(before.toString()) + "', after '" + esc(after.toString()) + "'";
            if (x.r.fault == null && (!before.toString().equals("CCLuaJIT machine: running; no abort requested\n")
                || !after.toString().startsWith("CCLuaJIT machine: running; abort requested (soft, hard)"))) {
                x.r.fault = x.r.extra;
            }
        }).run(machine, factory);
    }

    /**
     * One step on {@code spec-event}, and {@code during} on the test thread while {@code t.block()} blocks it; then
     * the release.
     */
    static void whileBlocked(EventRun x, Runnable during) throws InterruptedException {
        Thread worker = new Thread(() -> x.step(null, null), "spec-event");
        worker.start();
        try {
            if (!x.e.api.blocked.await(5, TimeUnit.SECONDS)) x.r.fault = "t.block() was not reached in 5 s";
            during.run();
        } finally {
            x.e.api.release.countDown();
            worker.join();
        }
    }

    /**
     * An S6a scenario: up to {@code events} calls {@code handleEvent(null, null)}, stopping after the first not OK,
     * with the trigger that {@code arm} sets up before the first.
     */
    static Body triggered(String bios, int events, Consumer<Trigger> arm) {
        return script(bios, null, x -> {
            arm.accept(x.trigger);
            for (int i = 0; i < events; i++) if (!x.step(null, null).kind().equals("OK")) break;
        });
    }

    /** Terminal line 0 is {@code text}, then only blanks. */
    static Function<Run, String> line0Is(String text) {
        return r -> r.line0.stripTrailing().equals(text) ? null : "terminal line 0 '" + esc(r.line0.stripTrailing())
            + "', expected '" + esc(text) + "'";
    }

    /** {@code t.mark()} was called {@code n} times. */
    static Function<Run, String> marks(int n) {
        return r -> r.marks == n ? null : "t.mark() called " + r.marks + " time(s), expected " + n;
    }

    /**
     * The machine of a scripted scenario: one {@code handleEvent} per {@link #step}, each recorded in the run, and
     * the scenario's {@link Trigger}.
     */
    static final class EventRun {
        final Env e;
        final Run r;
        final ILuaMachine m;
        final Trigger trigger;

        EventRun(Env e, Run r, ILuaMachine m) {
            this.e = e;
            this.r = r;
            this.m = m;
            trigger = new Trigger(e.api);
        }

        /** {@code handleEvent(name, args)}; {@code args} may be null. */
        Step step(String name, Object[] args) {
            Step s = e.event(m, r, name, args);
            r.steps.add(s);
            return s;
        }
    }

    /** The steps of an event scenario. */
    @FunctionalInterface
    interface Steps {
        void run(EventRun x) throws Exception;
    }

    /**
     * An event scenario (S2.md section 6.3): the machine runs {@link #SHOW} and then {@code bios}; with
     * {@code boot}, the first call is {@code handleEvent(null, null)}, as CC:T makes it (F23); then {@code steps};
     * then the machine is closed.
     */
    static Body events(String bios, boolean boot, Steps steps) {
        return script(SHOW + bios, null, x -> {
            if (boot) x.step(null, null);
            steps.run(x);
        });
    }

    /**
     * A scripted scenario: {@code before} acts on the timeout, if not null, before the machine is constructed
     * (scenario 71); the machine runs {@code bios}; then {@code steps}; then the trigger is stopped, and the machine
     * closed. A trigger action that did not run or threw becomes a last step {@code trigger}, so no check can pass.
     */
    static Body script(String bios, Consumer<SpecTimeout> before, Steps steps) {
        return (machine, factory) -> {
            Env e = new Env();
            Run r = new Run(machine);
            if (before != null) before.accept(e.timeout);
            ILuaMachine m;
            try {
                m = e.create(factory, bios);
            } catch (MachineException x) {
                r.exception = x.getMessage();
                e.finish(r);
                return r;
            }
            EventRun x = new EventRun(e, r, m);
            try {
                steps.run(x);
            } finally {
                try {
                    String fault = x.trigger.close();
                    if (fault != null) r.steps.add(new Step("trigger", fault));
                } finally {
                    m.close();
                }
            }
            e.finish(r);
            return r;
        };
    }

    /**
     * The trigger of a scenario (S6a.md section 6.3): one thread, {@code spec-trigger}, runs the actions in the order
     * they were added; each waits for its condition once the action before it has run, then for its delay. The
     * thread starts with the first action. {@link #close} interrupts it and waits for it, so no action outlives its
     * scenario; an action reaches only its own scenario's API, timeout and machine in any case.
     */
    static final class Trigger {
        private record Action(String what, AtomicInteger counter, int k, long ms, Consumer<SpecAPI> run) {
        }

        private final SpecAPI api;
        private final List<Action> added = new ArrayList<>();
        private final BlockingQueue<Action> queue = new LinkedBlockingQueue<>();
        private final AtomicInteger ran = new AtomicInteger();
        private volatile String failure;
        private Thread thread;

        Trigger(SpecAPI api) {
            this.api = api;
        }

        /** {@code run}, {@code ms} after the k-th {@code t.gate()}. */
        Trigger gate(int k, long ms, Consumer<SpecAPI> run) {
            return add(new Action(ms + " ms after t.gate() #" + k, api.gates, k, ms, run));
        }

        /** {@code run}, 50 ms after the k-th {@code t.mark()}. */
        Trigger mark(int k, Consumer<SpecAPI> run) {
            return add(new Action("50 ms after t.mark() #" + k, api.marks, k, 50, run));
        }

        /** {@code run}, {@code ms} after now, or after the action before it ran if that is later (scenario 61m). */
        Trigger after(long ms, Consumer<SpecAPI> run) {
            return add(new Action(ms + " ms after it was added", null, 0, ms, run));
        }

        private Trigger add(Action a) {
            added.add(a);
            queue.add(a);
            if (thread == null) {
                thread = new Thread(this::loop, "spec-trigger");
                thread.setDaemon(true);
                thread.start();
            }
            return this;
        }

        private void loop() {
            Action a = null;
            try {
                while (true) {
                    a = queue.take();
                    if (a.counter() != null) {
                        synchronized (a.counter()) {   // SpecAPI notifies it on each call
                            while (a.counter().get() < a.k()) a.counter().wait();
                        }
                    }
                    Thread.sleep(a.ms());
                    a.run().accept(api);
                    ran.incrementAndGet();
                }
            } catch (InterruptedException e) {
                // close()
            } catch (Throwable t) {
                failure = "the trigger action " + a.what() + " threw " + t;
                System.out.println("machineSpecs: " + failure);   // before a watchdog dump, if the step now hangs
            }
        }

        /** Stops the thread and waits for it: null if every action ran, else what went wrong. */
        String close() throws InterruptedException {
            if (thread == null) return null;
            thread.interrupt();
            thread.join();
            if (failure != null) return failure;
            return ran.get() == added.size() ? null : "the trigger action " + added.get(ran.get()).what()
                + " did not run";
        }
    }

    /**
     * The steps are exactly {@code want}, each a kind ({@code OK}, {@code TIMEOUT}, ...) or {@code <kind>: <the first
     * line of its message>} ({@code error: ...}, {@code throws: ...}).
     */
    static Function<Run, String> stepsAre(String... want) {
        return r -> {
            if (r.exception != null) return "MachineException: " + esc(r.exception);
            List<String> got = new ArrayList<>();
            for (Step s : r.steps) got.add(s.message() == null ? s.kind() : s.kind() + ": " + s.line(0));
            return got.equals(List.of(want)) ? null : "expected [" + esc(String.join(" ; ", want)) + "], got ["
                + esc(String.join(" ; ", got)) + "]";
        };
    }

    /** {@code n} times {@code OK}, then {@code then}. */
    static String[] oks(int n, String... then) {
        String[] a = new String[n + then.length];
        Arrays.fill(a, 0, n, "OK");
        System.arraycopy(then, 0, a, n, then.length);
        return a;
    }

    /** The {@link Integer}s 1 to n. */
    static Object[] ints(int n) {
        Object[] a = new Object[n];
        for (int i = 0; i < n; i++) a[i] = i + 1;
        return a;
    }

    /** The bytes 0 to 255. */
    static byte[] allBytes() {
        byte[] b = new byte[256];
        for (int i = 0; i < 256; i++) b[i] = (byte) i;
        return b;
    }

    /** The lines of {@code log} at {@code level} ({@code WARN}, {@code ERROR}) that contain each of {@code parts}. */
    static int logLines(String log, String level, String... parts) {
        int n = 0;
        for (String line : log.split("\n")) {
            if (!line.contains(" " + level + " ")) continue;
            boolean all = true;
            for (String p : parts) all &= line.contains(p);
            if (all) n++;
        }
        return n;
    }

    /** Exactly {@code n} lines at {@code level} contain every one of {@code parts}. */
    static Function<Run, String> logCount(String level, int n, String... parts) {
        return r -> {
            int got = logLines(r.log, level, parts);
            return got == n ? null : "expected " + n + " " + level + " line(s) with " + String.join(" and ", parts)
                + ", got " + got;
        };
    }

    /**
     * Scenario 26: the WARN line of an error with control characters, longer than the 1 KiB the log keeps of an
     * error value (LuaJITMachine.forLog); and the cut paths no run reaches ({@link LogFormatChecks}).
     */
    static Run logText(String machine, ILuaMachine.Factory factory) throws Exception {
        Run r = run(machine, factory, "error(string.rep(\"a\\1\", 600), 0)\n", 1);
        r.fault = LogFormatChecks.run();
        return r;
    }

    static String logTextExpect(Run r) {
        if (r.fault != null) return r.fault;
        String x = errorMatches(Pattern.compile("^a\u0001a\u0001")).apply(r);
        if (x != null) return x;
        String msg = r.last().message();
        String want = "Top level coroutine errored: " + LogFormatChecks.forLog(msg, msg.indexOf("\nstack traceback:"));
        if (!want.contains("a\\x01a\\x01") || !want.contains("...\\nstack traceback:")) {
            return "unexpected expectation (no escape, or no cut): " + esc(want.substring(0, 80));
        }
        for (String line : r.log.split("\n")) {
            if (line.contains(" WARN ") && line.stripTrailing().endsWith(want)) return null;
        }
        return "no WARN line ends with '" + esc(want.substring(0, 60)) + "...'";
    }

    /**
     * Scenario 27: every write to System.err throws (a failing logger) while the constructor and handleEvent run.
     * The log calls that then throw: the WARN for an API without methods (constructor), the ERROR of a method that
     * throws ({@code call}), the WARN for a result type not seen before ({@code unknown}) and the WARN of the Lua
     * error ({@code handleEvent}). The machine must still be made, and the result must still be the Lua error
     * (review R4). The window has a PrintStream of its own, dropped afterwards: a write that throws leaves text in
     * the stream's buffers, which must not reach a later scenario's log.
     */
    static Run logFailure(String machine, ILuaMachine.Factory factory) throws Exception {
        Env e = new Env(new EmptyApi());
        Run r = new Run(machine);
        int before = tee.injected();
        PrintStream saved = System.err;
        System.setErr(new PrintStream(tee, true, saved.charset()));   // slf4j-simple reads System.err on each call
        tee.failWrites(true);
        try {
            ILuaMachine m;
            try {
                m = e.create(factory, "local ok, x = pcall(t.boom)\nlocal u = t.unseen()\n"
                    + "error(tostring(ok) .. \"|\" .. x .. \"|\" .. tostring(u), 0)\n");
            } catch (MachineException x) {
                r.exception = x.getMessage();
                return r;
            }
            try {
                r.steps.add(e.event(m, r));
            } finally {
                m.close();
            }
        } finally {
            tee.failWrites(false);
            System.setErr(saved);
            e.finish(r);
        }
        int injected = tee.injected() - before;
        r.extra = injected + " failed write(s)";
        if (injected < 4) {
            r.fault = "expected 4 log calls to fail (constructor, call, unknown, handleEvent), got " + injected;
        }
        return r;
    }

    /** An API without methods: the constructor logs a WARN for it (as Cobalt does). */
    static final class EmptyApi implements ILuaAPI {
        @Override
        public String[] getNames() {
            return new String[]{ "empty" };
        }
    }

    /**
     * Scenario 28: constructors that fail in ways addon code or a bios stream can cause. Only IOException and
     * MachineException may leave the constructor (F15; guide findings 1 and 2, review R3). All four fail before
     * NativeMachine.create, so no native machine is made; the free after a failed create is tested by scenarios 14
     * and 15.
     */
    static Run constructorFailures(String machine, ILuaMachine.Factory factory) {
        Run r = new Run(machine);
        List<String> got = new ArrayList<>();
        got.add(construct(factory, new Env(), failing(new IOException("injected"))));
        got.add(construct(factory, new Env(), failing(new RuntimeException("injected"))));
        got.add(construct(factory, new Env(new ThrowingApi(new Nasty())), G1_BIOS));
        got.add(construct(factory, new Env(new ThrowingApi(new TimeoutException("injected"))), G1_BIOS));
        r.extra = String.join(" | ", got);
        r.steps.add(new Step("constructors", null));
        return r;
    }

    static String constructorExpect(Run r) {
        String want = String.join(" | ", "IOException: injected",
            "MachineException: CCLuaJIT could not start: java.lang.RuntimeException: injected",
            "MachineException: CCLuaJIT could not start: " + Nasty.class.getName(),
            "MachineException: CCLuaJIT could not start: java.util.concurrent.TimeoutException: injected");
        return r.extra.equals(want) ? null : "expected '" + want + "'";
    }

    /** What one constructor call threw, for scenario 28. */
    static String construct(ILuaMachine.Factory factory, Env e, Object bios) {
        InputStream in = bios instanceof InputStream s ? s
            : new ByteArrayInputStream(((String) bios).getBytes(StandardCharsets.ISO_8859_1));
        try {
            factory.create(e.env, in).close();
            return "created";
        } catch (IOException x) {
            return "IOException: " + x.getMessage();
        } catch (MachineException x) {
            return "MachineException: " + x.getMessage();
        } catch (Throwable t) {
            return "threw " + t.getClass().getName();
        }
    }

    /** A bios stream whose every read throws {@code t}. */
    static InputStream failing(Throwable t) {
        return new InputStream() {
            @Override
            public int read() throws IOException {
                throw MachineSpecs.<IOException>sneaky(t);
            }

            @Override
            public int read(byte[] b, int off, int len) throws IOException {
                throw MachineSpecs.<IOException>sneaky(t);
            }
        };
    }

    /** Throws {@code t}, checked or not, without declaring it: what Kotlin or Lombok addon code can do. */
    @SuppressWarnings("unchecked")
    static <T extends Throwable> RuntimeException sneaky(Throwable t) throws T {
        throw (T) t;
    }

    /** An addon API whose {@code getNames} throws. */
    static final class ThrowingApi implements ILuaAPI {
        private final Throwable t;

        ThrowingApi(Throwable t) {
            this.t = t;
        }

        @Override
        public String[] getNames() {
            throw MachineSpecs.<RuntimeException>sneaky(t);
        }

        @Override
        public String toString() {
            return "MachineSpecs.ThrowingApi";
        }
    }

    /** An exception whose {@code toString} throws. */
    static final class Nasty extends RuntimeException {
        Nasty() {
            super("nasty", null, false, false);
        }

        @Override
        public String toString() {
            throw new IllegalStateException("MachineSpecs: Nasty.toString");
        }
    }

    /** Scenario 1: the constructor, handleEvent and close each on a thread of its own; then the machine is closed. */
    static Run g1(String machine, ILuaMachine.Factory factory) throws Exception {
        Env e = new Env();
        Run r = new Run(machine);
        ILuaMachine m;
        try {
            m = onThread("spec-create", () -> e.create(factory, G1_BIOS));
        } catch (MachineException x) {
            r.exception = x.getMessage();
            e.finish(r);
            return r;
        }
        try {
            r.steps.add(onThread("spec-event", () -> e.event(m, r)));
            onThread("spec-close", () -> {
                m.close();
                return null;
            });
            e.finish(r);   // the terminal as the bios left it
            r.steps.add(e.event(m, r));
            m.close();
            m.close();
        } finally {
            m.close();   // so that a failure here does not leave a machine for the next scenario's LIVE check
        }
        r.extra = "create on spec-create, handleEvent on spec-event, close on spec-close";
        return r;
    }

    /** What scenario 1 expects of a run (also for each run of scenario 21). */
    static String g1Expect(Run r) {
        if (r.exception != null) return "MachineException: " + esc(r.exception);
        if (r.steps.size() != 2) return "expected 2 steps, got " + r.steps.size();
        Step s = r.steps.get(0);
        if (!s.kind().equals("error") || !s.line(0).equals("bios.lua:3: boom")) return "step 1: " + s.show();
        if (!s.message().contains("\n\tbios.lua:3: in main chunk")) return "no frame 'bios.lua:3: in main chunk'";
        Step t = r.steps.get(1);
        if (!t.kind().equals("throws")
            || !t.message().equals("java.lang.IllegalStateException: Machine has been closed")) {
            return "step 2: " + t.show();
        }
        if (!r.line0.startsWith("hi") || r.cursorX != 2) {
            return "terminal: '" + esc(r.line0.stripTrailing()) + "', cursor x " + r.cursorX;
        }
        return null;
    }

    /**
     * Scenario 19: close() from another thread while a host call blocks; then the host call returns. The scenario
     * fails unless the host call was reached, close() returned within 2 s while it blocked, and the host call was
     * released by the test (not by its own 10 s limit).
     */
    static Run closeWhileRunning(String machine, ILuaMachine.Factory factory) throws Exception {
        Env e = new Env();
        Run r = new Run(machine);
        ILuaMachine m = e.create(factory, "t.block()\nerror(\"not stopped\", 0)\n");
        try {
            AtomicReference<Step> result = new AtomicReference<>();
            Thread worker = new Thread(() -> result.set(e.event(m, r)), "spec-event");
            worker.start();
            if (!e.api.blocked.await(5, TimeUnit.SECONDS)) r.fault = "t.block() was not reached in 5 s";
            Thread closer = new Thread(m::close, "spec-close");
            closer.start();
            closer.join(2000);
            if (closer.isAlive() && r.fault == null) r.fault = "close() did not return in 2 s during t.block()";
            e.api.release.countDown();
            worker.join();
            closer.join();
            if (!e.api.released && r.fault == null) {
                r.fault = "t.block() did not end through the test's release (timed out or interrupted)";
            }
            r.steps.add(result.get());
        } finally {
            e.api.release.countDown();
            m.close();
        }
        e.finish(r);
        r.extra = "close() on spec-close during t.block()";
        return r;
    }

    /** Scenario 21: scenario 1 on 200 machines, one after another, each checked as scenario 1 is. */
    static Run churn(String machine, ILuaMachine.Factory factory) throws Exception {
        Run r = new Run(machine);
        int good = 0;
        String first = null;
        for (int i = 0; i < 200; i++) {
            Run one = g1(machine, factory);
            String x = g1Expect(one);
            if (x == null) x = traceback(one);
            if (x == null) good++;
            else if (first == null) first = "run " + i + ": " + x;
        }
        r.extra = good + " of 200 passed scenario 1's checks" + (first != null ? "; " + first : "");
        r.steps.add(new Step("churn", null));
        return r;
    }

    // ---- Comparison -------------------------------------------------------------------------------------------------

    /**
     * Null if the two runs agree on what the differential compares: the {@code MachineException} text, the kind and
     * first message line of each step, and terminal line 0. With {@code exceptLastLine}, the first line of the last
     * step is left out.
     */
    static String differ(Run a, Run b, boolean exceptLastLine) {
        if (!java.util.Objects.equals(a.exception, b.exception)) {
            return "MachineException '" + esc(a.exception) + "' vs '" + esc(b.exception) + "'";
        }
        if (a.steps.size() != b.steps.size()) return a.steps.size() + " vs " + b.steps.size() + " results";
        for (int i = 0; i < a.steps.size(); i++) {
            Step x = a.steps.get(i), y = b.steps.get(i);
            if (!x.kind().equals(y.kind())) return "result " + (i + 1) + ": " + x.kind() + " vs " + y.kind();
            boolean skip = exceptLastLine && i == a.steps.size() - 1;
            if (!skip && !x.line(0).equals(y.line(0))) {
                return "result " + (i + 1) + ": '" + esc(x.line(0)) + "' vs '" + esc(y.line(0)) + "'";
            }
        }
        if (!a.line0.equals(b.line0)) {
            return "terminal line 0 '" + esc(a.line0.stripTrailing()) + "' vs '" + esc(b.line0.stripTrailing()) + "'";
        }
        return null;
    }

    /**
     * Every error result of a Lua error must carry a traceback: its second line is {@code stack traceback:} (D7,
     * F21). {@link Run#noTraceback} lists the steps whose error is not a Lua error.
     */
    static String traceback(Run r) {
        for (int i = 0; i < r.steps.size(); i++) {
            Step s = r.steps.get(i);
            if (s.kind().equals("error") && !r.noTraceback.contains(i) && !s.line(1).equals("stack traceback:")) {
                return r.machine + ": error without 'stack traceback:' as its second line: " + s.show();
            }
        }
        return null;
    }

    static int warnings(String log, String what) {
        int n = 0;
        for (String line : log.split("\n")) if (line.contains("WARN") && line.contains(what)) n++;
        return n;
    }

    // ---- Running ----------------------------------------------------------------------------------------------------

    static Run runOne(Scenario s, String machine, ILuaMachine.Factory factory, long watchdogS) throws Exception {
        ScheduledFuture<?> dog = watchdog(s.id() + " " + s.name() + " (" + machine + ")", watchdogS);
        tee.start();
        Run r = null;
        long t0 = System.nanoTime();
        try {
            r = s.body().run(machine, factory);
            return r;
        } finally {
            String log = tee.stop();
            if (r != null) {
                r.log = log;
                r.runNanos = System.nanoTime() - t0;
            }
            dog.cancel(false);
        }
    }

    static void scenario(Scenario s, ILuaMachine.Factory luajit, ILuaMachine.Factory cobalt) {
        List<String> problems = new ArrayList<>();
        String note = "";
        Run lj = null, co = null;
        try {
            // Counted per scenario, so a leak is reported by the scenario that made it and no other.
            int live0 = NativeMachine.live(), leaked0 = NativeMachine.leaked();
            lj = runOne(s, "luajit", luajit, 10);
            String x = s.expect().apply(lj);
            if (x != null) problems.add(x);
            if ((x = traceback(lj)) != null) problems.add(x);
            if (NativeMachine.live() != live0) {
                problems.add((NativeMachine.live() - live0) + " native machine(s) left live");
            }
            if (NativeMachine.leaked() != leaked0) {
                problems.add((NativeMachine.leaked() - leaked0) + " native free(s) refused (leaked)");
            }
            if (!s.luajitOnly()) {
                co = runOne(s, "cobalt", cobalt, 10);
                if ((x = traceback(co)) != null) problems.add(x);
                String d = differ(lj, co, false);
                if (d == null) {
                    if (s.allow() != null) note = "allow-list entry not needed: " + s.allow().reason();
                } else if (s.allow() != null && s.allow().accepts().test(lj, co)) {
                    note = "allowed (" + s.allow().reason() + "): " + d;
                } else {
                    problems.add("differs from Cobalt: " + d);
                }
            } else if (s.deviation() != null) {
                co = runOne(s, "cobalt", cobalt, 10);
                note = "planned deviation, not compared (S6a.md section 2.2); Cobalt's first line "
                    + (co.last().line(0).equals(s.deviation()) ? "is" : "is not") + " the planned '"
                    + esc(s.deviation()) + "'";
            }
        } catch (Throwable t) {
            problems.add("threw " + t);
            t.printStackTrace(System.out);
        }
        String verdict = !problems.isEmpty() ? "FAIL" : note.startsWith("allowed") ? "allowed" : "ok";
        switch (verdict) {
            case "FAIL" -> failed++;
            case "allowed" -> allowed++;
            default -> passed++;
        }
        String took = lj == null ? "" : " (luajit " + lj.runNanos / 1_000_000 + " ms"
            + (co == null ? "" : ", cobalt " + co.runNanos / 1_000_000 + " ms") + ")";
        System.out.println(String.format("%-4s %-3s %s%s", verdict.equals("allowed") ? "ok" : verdict, s.id(), s.name(),
            took));
        System.out.println("       luajit: " + (lj == null ? "-" : lj.show()));
        if (co != null) System.out.println("       cobalt: " + co.show());
        for (String p : problems) System.out.println("       problem: " + p);
        if (!note.isEmpty()) System.out.println("       note: " + note);
        report.add(String.join("\t", s.id(), s.name(), verdict, lj == null ? "-" : lj.show(),
            co == null ? "-" : co.show(), String.join("; ", problems) + (note.isEmpty() ? "" : " " + note)));
    }

    /** Arms the watchdog: after {@code seconds}, print every thread's stack and halt the JVM with exit code 2. */
    static ScheduledFuture<?> watchdog(String what, long seconds) {
        return WATCHDOG.schedule(() -> haltWithStacks("machineSpecs: " + what + " did not finish in " + seconds
            + " s; halting"), seconds, TimeUnit.SECONDS);
    }

    /** Prints {@code line} and every thread's stack, then halts the JVM with exit code 2 (also for LockStress). */
    static void haltWithStacks(String line) {
        System.out.println(line);
        for (Map.Entry<Thread, StackTraceElement[]> e : Thread.getAllStackTraces().entrySet()) {
            System.out.println("  thread " + e.getKey().getName() + " (" + e.getKey().getState() + ")");
            for (StackTraceElement f : e.getValue()) System.out.println("      at " + f);
        }
        System.out.flush();
        Runtime.getRuntime().halt(2);
    }

    // ---- Option B: through Computer ---------------------------------------------------------------------------------

    /** Records what the machines made by a factory do. */
    static final class Recorder {
        final AtomicInteger creates = new AtomicInteger(), closes = new AtomicInteger();
        /** The {@code handleEvent} calls in progress, which each {@code close()} reads. */
        final AtomicInteger inEvent = new AtomicInteger();
        final List<MachineResult> results = new CopyOnWriteArrayList<>();
        final List<Close> closeCalls = new CopyOnWriteArrayList<>();
        /** Counted down when a {@code close()} returns: {@code p4.waitClose()} waits for it (B6). */
        final CountDownLatch closed = new CountDownLatch(1);
        volatile String createThread = "-", eventThread = "-";
        /** {@code System.nanoTime()} when the first {@code handleEvent} began and when the last one returned. */
        volatile long firstEvent, lastResult;

        /** The time from the start of the first {@code handleEvent}, when CC:T's 7 s budget starts. */
        String ms(long nanos) {
            return String.format("%.1f ms", (nanos - firstEvent) / 1e6);
        }

        String closeText() {
            return closeCalls.stream().map(c -> c.thread() + " at " + ms(c.at())
                + (c.inEvent() ? " during handleEvent" : "")).collect(Collectors.joining(", "));
        }
    }

    /** A {@code close()}: its thread, whether {@code handleEvent} was running, and its {@code System.nanoTime()}. */
    record Close(String thread, boolean inEvent, long at) {
        boolean fromMonitor() {
            return thread.startsWith("ComputerCraft-Computer-Monitor-");
        }
    }

    static ILuaMachine.Factory recording(ILuaMachine.Factory inner, AtomicReference<Recorder> current) {
        return (env, bios) -> {
            Recorder rec = current.get();
            rec.creates.incrementAndGet();
            rec.createThread = Thread.currentThread().getName();
            ILuaMachine m = inner.create(env, bios);
            return new ILuaMachine() {
                @Override
                public MachineResult handleEvent(String name, Object[] args) {
                    rec.eventThread = Thread.currentThread().getName();
                    if (rec.firstEvent == 0) rec.firstEvent = System.nanoTime();
                    rec.inEvent.incrementAndGet();
                    MachineResult r;
                    try {
                        r = m.handleEvent(name, args);
                    } finally {
                        rec.inEvent.decrementAndGet();
                    }
                    rec.lastResult = System.nanoTime();
                    rec.results.add(r);
                    return r;
                }

                @Override
                public void printExecutionState(StringBuilder out) {
                    m.printExecutionState(out);
                }

                @Override
                public void close() {
                    rec.closeCalls.add(new Close(Thread.currentThread().getName(), rec.inEvent.get() > 0,
                        System.nanoTime()));
                    rec.closes.incrementAndGet();
                    try {
                        m.close();
                    } finally {
                        rec.closed.countDown();
                    }
                }
            };
        };
    }

    /**
     * B6's API {@code p4}. {@code p4.waitClose()} keeps the worker inside {@code handleEvent} until a {@code close()}
     * has returned, so the Monitor's {@code close()} comes while the resume runs. Public, so CC:T finds the method.
     */
    public static final class P4API implements ILuaAPI {
        private final Recorder rec;

        P4API(Recorder rec) {
            this.rec = rec;
        }

        @Override
        public String[] getNames() {
            return new String[]{ "p4" };
        }

        /** Returns once the recorder has seen a {@code close()} return, or after 5 s. */
        @LuaFunction
        public final void waitClose() {
            try {
                if (!rec.closed.await(5, TimeUnit.SECONDS)) System.out.println("p4.waitClose: no close() in 5 s");
            } catch (InterruptedException e) {
                System.out.println("p4.waitClose: interrupted");
                Thread.currentThread().interrupt();
            }
        }
    }

    static void optionB(ILuaMachine.Factory luajit) throws Exception {
        // Above the worst case of the waits below (7 drives of at most 20 s, and 3 s in B3: 143 s), so that a
        // condition that is never met is reported as a FAIL of its check, not as a halt.
        ScheduledFuture<?> dog = watchdog("Option B", 180);
        AtomicReference<String> bios = new AtomicReference<>(G1_BIOS);
        AtomicReference<Recorder> current = new AtomicReference<>(new Recorder());
        GlobalEnvironment global = new GlobalEnvironment() {
            @Override
            public String getHostString() {
                return HOST;
            }

            @Override
            public String getUserAgent() {
                return "computercraft/" + HeadlessRunner.CCT_VERSION + " MachineSpecs";
            }

            @Override
            public Mount getRomMount() {
                return new MemoryMount();
            }

            @Override
            public InputStream getLuaBios() {
                return new ByteArrayInputStream(bios.get().getBytes(StandardCharsets.ISO_8859_1));
            }
        };
        ComputerEnvironment computerEnv = new ComputerEnvironment() {
            @Override
            public int getDay() {
                return 1;
            }

            @Override
            public double getTimeOfDay() {
                return 6.0;
            }

            @Override
            public MetricsObserver getMetrics() {
                return MetricsObserver.discard();
            }

            @Override
            public WritableMount createRootMount() {
                return new MemoryMount();
            }
        };
        MainThread mainThread = new MainThread();
        Computer computer4;
        ComputerContext ctx = ComputerContext.builder(global).computerThreads(2).mainThreadScheduler(mainThread)
            .luaFactory(recording(luajit, current)).disableHttp().build();
        try {
            // B1: the G1 bios through a real Computer.
            Recorder rec = current.get();
            Terminal term = new Terminal(51, 19, false);
            Computer computer = new Computer(ctx, computerEnv, term, 0);
            computer.turnOn();
            drive(computer, mainThread, () -> !rec.results.isEmpty() && rec.closes.get() >= 1);
            List<String> p = new ArrayList<>();
            Step s = rec.results.isEmpty() ? new Step("none", null) : step(rec.results.get(0));
            if (!s.kind().equals("error") || !s.line(0).equals("bios.lua:3: boom") || !s.line(1).equals(
                "stack traceback:")) p.add("result " + s.show());
            if (!term.getLine(0).toString().startsWith("Error running computer")) {
                p.add("terminal line 0 '" + esc(term.getLine(0).toString().stripTrailing()) + "'");
            }
            if (!term.getLine(1).toString().startsWith("bios.lua:3: boom")) {
                p.add("terminal line 1 '" + esc(term.getLine(1).toString().stripTrailing()) + "'");
            }
            if (rec.closes.get() < 1) p.add("close() was not called");
            optionResult("B1", "error bios through Computer", p, "result " + s.show() + "; close() called "
                + rec.closes.get() + " time(s); create on " + rec.createThread + ", handleEvent on "
                + rec.eventThread);

            // B2: a bios that does not compile; turning the computer on again calls the factory again.
            Recorder rec2 = new Recorder();
            current.set(rec2);
            bios.set("x = = 1\n");
            Terminal term2 = new Terminal(51, 19, false);
            Computer computer2 = new Computer(ctx, computerEnv, term2, 1);
            // CC:T resets the terminal before it calls the factory and writes the failure after it, line 0 first:
            // so wait for both lines of this boot's failure, not just for the factory call.
            java.util.function.BooleanSupplier shown = () -> term2.getLine(0).toString().startsWith(
                "Error loading bios.lua") && !term2.getLine(1).toString().isBlank();
            computer2.turnOn();
            drive(computer2, mainThread, () -> rec2.creates.get() >= 1 && shown.getAsBoolean());
            String first = term2.getLine(1).toString().stripTrailing();
            computer2.turnOn();
            drive(computer2, mainThread, () -> rec2.creates.get() >= 2 && shown.getAsBoolean());
            String second = term2.getLine(1).toString().stripTrailing();
            p = new ArrayList<>();
            if (!term2.getLine(0).toString().startsWith("Error loading bios.lua")) {
                p.add("terminal line 0 '" + esc(term2.getLine(0).toString().stripTrailing()) + "'");
            }
            for (String line : List.of(first, second)) {
                if (!line.equals("bios.lua:1: unexpected symbol near '='")) {
                    p.add("terminal line 1 '" + esc(line) + "'");
                }
            }
            if (rec2.creates.get() != 2) p.add("the factory was called " + rec2.creates.get() + " time(s), expected 2");
            optionResult("B2", "syntax error, retried", p, "factory called " + rec2.creates.get()
                + " time(s); line 1 '" + esc(first) + "', then '" + esc(second) + "'");

            // B4: events queued through Computer reach the bios in order (S2), one per work unit (F32).
            Recorder rec4 = new Recorder();
            current.set(rec4);
            bios.set(SHOW + "local a = show(coroutine.yield()) local b = show(coroutine.yield()) "
                + "local c = show(coroutine.yield()) error(a .. \";\" .. b .. \";\" .. c, 0)\n");
            Terminal term4 = new Terminal(51, 19, false);
            computer4 = new Computer(ctx, computerEnv, term4, 2);
            computer4.turnOn();
            drive(computer4, mainThread, () -> !rec4.results.isEmpty());   // the first OK: the computer is on
            computer4.queueEvent("char", new Object[]{"a"});
            computer4.queueEvent("char", new Object[]{new byte[]{97}});
            computer4.queueEvent("redstone", null);
            drive(computer4, mainThread, () -> rec4.results.stream().anyMatch(MachineResult::isError)
                && rec4.closes.get() >= 1);
            List<String> kinds = new ArrayList<>();
            for (MachineResult res : rec4.results) kinds.add(step(res).kind());
            Step last = rec4.results.isEmpty() ? new Step("none", null)
                : step(rec4.results.get(rec4.results.size() - 1));
            p = new ArrayList<>();
            if (!kinds.equals(List.of("OK", "OK", "OK", "error"))) p.add("results " + kinds);
            if (!last.line(0).equals("2,s4[99.104.97.114],s1[97];2,s4[99.104.97.114],s1[97];"
                + "1,s8[114.101.100.115.116.111.110.101]") || !last.line(1).equals("stack traceback:")) {
                p.add("last result " + last.show());
            }
            if (!term4.getLine(0).toString().startsWith("Error running computer")) {
                p.add("terminal line 0 '" + esc(term4.getLine(0).toString().stripTrailing()) + "'");
            }
            if (rec4.closes.get() < 1) p.add("close() was not called");
            optionResult("B4", "queued events", p, "results " + kinds + ", last " + last.show() + "; close() called "
                + rec4.closes.get() + " time(s)");

            // B5: a loop that catches the soft abort runs into CC:T's hard abort, 8.5 s into the unit (P4, D43).
            Recorder rec5 = new Recorder();
            current.set(rec5);
            bios.set("while true do pcall(function() while true do end end) end\n");
            Terminal term5 = new Terminal(51, 19, false);
            Computer computer5 = new Computer(ctx, computerEnv, term5, 3);
            computer5.turnOn();
            // CC:T writes the screen only after handleEvent returns (CE:552-556): wait for line 1, as B2 does.
            drive(computer5, mainThread, () -> rec5.results.contains(MachineResult.TIMEOUT)
                && !term5.getLine(1).toString().isBlank());
            Close monitor = rec5.closeCalls.stream().filter(Close::fromMonitor).findFirst().orElse(null);
            optionResult("B5", "p4_runaway", p4Problems(rec5, term5), p4Detail(rec5) + "; printed, not required "
                + "(F63): a close() from the Monitor " + (monitor == null ? "did not come"
                : "came, " + (monitor.inEvent() ? "during" : "after") + " handleEvent"));

            // B6: p4.waitClose() holds the worker in handleEvent after the soft abort, so the Monitor's close() at
            // the hard abort comes while the resume runs.
            Recorder rec6 = new Recorder();
            current.set(rec6);
            bios.set("while true do pcall(function() while true do end end) p4.waitClose() end\n");
            Terminal term6 = new Terminal(51, 19, false);
            Computer computer6 = new Computer(ctx, computerEnv, term6, 4);
            computer6.addApi(new P4API(rec6));
            computer6.turnOn();
            drive(computer6, mainThread, () -> rec6.results.contains(MachineResult.TIMEOUT)
                && !term6.getLine(1).toString().isBlank());
            p = p4Problems(rec6, term6);
            if (rec6.closeCalls.stream().noneMatch(c -> c.fromMonitor() && c.inEvent())) {
                p.add("no close() from ComputerCraft-Computer-Monitor-* while handleEvent was running");
            }
            optionResult("B6", "p4_close_during_event", p, p4Detail(rec6));

            // B3: the context closes in time; true also shows that no worker was abandoned (F47).
            List<Computer> all = List.of(computer, computer2, computer4, computer5, computer6);
            for (Computer c : all) c.shutdown();
            for (int i = 0; i < 20 && all.stream().anyMatch(Computer::isOn); i++) {
                for (Computer c : all) c.tick();
                Thread.sleep(50);
            }
            boolean closed = ctx.close(2, TimeUnit.SECONDS);
            optionResult("B3", "context closes", closed ? List.of() : List.of("ctx.close(2, SECONDS) returned false"),
                "ctx.close(2, SECONDS) = " + closed);
        } finally {
            dog.cancel(false);
        }
    }

    static void drive(Computer computer, MainThread mainThread, java.util.function.BooleanSupplier done)
        throws InterruptedException {
        long end = System.nanoTime() + TimeUnit.SECONDS.toNanos(20);
        while (!done.getAsBoolean() && System.nanoTime() < end) {
            computer.tick();
            mainThread.tick();
            Thread.sleep(20);
        }
    }

    /** B5's and B6's common checks: one {@code TIMEOUT}, and the screen CC:T shows for it (a prompt abort, F47). */
    static List<String> p4Problems(Recorder rec, Terminal term) {
        List<String> p = new ArrayList<>();
        List<String> kinds = rec.results.stream().map(r -> step(r).kind()).toList();
        if (!kinds.equals(List.of("TIMEOUT"))) p.add("results " + kinds);
        String line0 = term.getLine(0).toString().stripTrailing(), line1 = term.getLine(1).toString().stripTrailing();
        if (!line0.equals("Error running computer")) p.add("terminal line 0 '" + esc(line0) + "'");
        if (!line1.equals(TOO_LONG)) p.add("terminal line 1 '" + esc(line1) + "'");
        return p;
    }

    static String p4Detail(Recorder rec) {
        return "results " + rec.results.stream().map(r -> step(r).kind()).toList() + ", the last at "
            + rec.ms(rec.lastResult) + " on " + rec.eventThread + "; close() calls: " + rec.closeText();
    }

    static void optionResult(String id, String name, List<String> problems, String detail) {
        String verdict = problems.isEmpty() ? "ok" : "FAIL";
        if (problems.isEmpty()) passed++;
        else failed++;
        System.out.println(String.format("%-4s %-3s %s", verdict, id, name));
        System.out.println("       " + detail);
        for (String p : problems) System.out.println("       problem: " + p);
        report.add(String.join("\t", id, name, verdict, detail, "-", String.join("; ", problems)));
    }

    // ---- Main -------------------------------------------------------------------------------------------------------

    public static void main(String[] args) throws Exception {
        Path reportFile = null;
        for (int i = 0; i < args.length; i++) {
            if (args[i].equals("--report") && i + 1 < args.length) reportFile = Path.of(args[++i]);
            else throw new IllegalArgumentException("usage: MachineSpecs [--report <file.tsv>]");
        }
        // A run that halts or exits early writes no report: never leave the previous run's report behind.
        if (reportFile != null) Files.deleteIfExists(reportFile);
        tee = new Tee(System.err);
        System.setErr(new PrintStream(tee, true, System.err.charset()));
        System.out.println("machineSpecs: java " + System.getProperty("java.version") + " on "
            + System.getProperty("os.name") + " " + System.getProperty("os.arch") + ", CC:T "
            + HeadlessRunner.CCT_VERSION);

        String dir = System.getProperty("ccluajit.nativeDir");
        Path cache = dir != null ? Path.of(dir) : Path.of(System.getProperty("java.io.tmpdir"), "ccluajit-natives");
        try {
            System.out.println("natives: " + NativeLibrary.ensureLoaded(cache));
        } catch (Exception | LinkageError e) {
            System.out.println("machineSpecs: the natives could not be loaded: " + e);
            System.exit(3);
        }

        ILuaMachine.Factory luajit = LuaJITMachine::new, cobalt = CobaltLuaMachine::new;
        for (Scenario s : scenarios()) scenario(s, luajit, cobalt);
        try {
            optionB(luajit);
        } catch (Throwable t) {
            failed++;
            System.out.println("FAIL B   Option B threw " + t);
            t.printStackTrace(System.out);
        }

        System.out.println("machineSpecs: " + (passed + allowed) + " passed (" + allowed + " with an allowed "
            + "difference from Cobalt), " + failed + " failed; native machines live " + NativeMachine.live()
            + ", leaked " + NativeMachine.leaked());
        if (reportFile != null) {
            Files.createDirectories(reportFile.toAbsolutePath().getParent());
            List<String> lines = new ArrayList<>();
            lines.add("id\tname\tverdict\tluajit\tcobalt\tproblems and notes");
            lines.addAll(report);
            Files.write(reportFile, lines, StandardCharsets.UTF_8);
            System.out.println("report: " + reportFile.toAbsolutePath());
        }
        System.out.flush();
        System.exit(failed == 0 && NativeMachine.live() == 0 && NativeMachine.leaked() == 0 ? 0 : 1);
    }

    // ---- Helpers ----------------------------------------------------------------------------------------------------

    /** Runs {@code c} on a new thread named {@code name}, waits for it, and passes on what it threw. */
    @SuppressWarnings("unchecked")
    static <T> T onThread(String name, Callable<T> c) throws Exception {
        Object[] box = new Object[2];
        Thread t = new Thread(() -> {
            try {
                box[0] = c.call();
            } catch (Throwable x) {
                box[1] = x;
            }
        }, name);
        t.start();
        t.join();
        if (box[1] instanceof Exception x) throw x;
        if (box[1] instanceof Error x) throw x;
        return (T) box[0];
    }

    /** For the report: control characters and anything outside printable ASCII as escapes. */
    static String esc(String s) {
        if (s == null) return "null";
        StringBuilder b = new StringBuilder();
        for (int i = 0; i < s.length(); i++) {
            char c = s.charAt(i);
            if (c == '\n') b.append("\\n");
            else if (c == '\t') b.append("\\t");
            else if (c == '\\') b.append("\\\\");
            else if (c < 0x20 || c > 0x7e) b.append(String.format("\\u%04x", (int) c));
            else b.append(c);
        }
        return b.toString();
    }

    /**
     * Passes everything to {@code out}, and keeps a copy while started. While {@link #failWrites} is on, every write
     * throws instead (scenario 27: a logger that fails).
     */
    static final class Tee extends OutputStream {
        private final OutputStream out;
        private ByteArrayOutputStream copy;   // guarded by this
        private volatile boolean fail;
        private final AtomicInteger injected = new AtomicInteger();

        Tee(OutputStream out) {
            this.out = out;
        }

        void failWrites(boolean on) {
            fail = on;
        }

        /** Writes that threw because of {@link #failWrites}. */
        int injected() {
            return injected.get();
        }

        private void maybeFail() {
            if (fail) {
                injected.incrementAndGet();
                throw new IllegalStateException("MachineSpecs: injected log failure");
            }
        }

        synchronized void start() {
            copy = new ByteArrayOutputStream();
        }

        /** The copy since {@link #start}, and stops copying. */
        synchronized String stop() {
            String s = copy == null ? "" : copy.toString(StandardCharsets.UTF_8);
            copy = null;
            return s;
        }

        @Override
        public synchronized void write(int b) throws IOException {
            maybeFail();
            out.write(b);
            if (copy != null) copy.write(b);
        }

        @Override
        public synchronized void write(byte[] b, int off, int len) throws IOException {
            maybeFail();
            out.write(b, off, len);
            if (copy != null) copy.write(b, off, len);
        }

        @Override
        public void flush() throws IOException {
            out.flush();
        }
    }
}

// Java harness for two popular automaton libraries:
//   lucene : org.apache.lucene.util.automaton (MinimizationOperations, Hopcroft)
//   brics  : dk.brics.automaton (Automaton.minimize)
// Reads the same neutral table and corpus as the C++ benchmarks.
import java.io.*;
import java.nio.*;
import java.nio.charset.StandardCharsets;
import java.nio.file.*;
import java.util.*;
import java.lang.management.*;

class HeapSampler extends Thread {
    volatile boolean running = true;
    volatile long peak = 0;
    public void run() {
        while (running) {
            long u = ManagementFactory.getMemoryMXBean().getHeapMemoryUsage().getUsed();
            if (u > peak) peak = u;
            try { Thread.sleep(1); } catch (InterruptedException e) { return; }
        }
    }
    void stopIt() { running = false; }
    long peak() { return peak; }
}

public class bench_java {
    static long heapUsed() { return ManagementFactory.getMemoryMXBean().getHeapMemoryUsage().getUsed(); }
    static long heapAfterGc() {
        System.gc();
        try { Thread.sleep(100); } catch (InterruptedException e) {}
        return heapUsed();
    }
    static long peakRssKb() {
        try (BufferedReader r = new BufferedReader(new FileReader("/proc/self/status"))) {
            String line;
            while ((line = r.readLine()) != null)
                if (line.startsWith("VmHWM:")) {
                    String[] p = line.trim().split("\\s+");
                    return Long.parseLong(p[1]);
                }
        } catch (IOException e) { }
        return -1;
    }
    static int n, k;
    static byte[] accept;
    static int[] trans;
    static byte[][] keys;
    static long corpusBytes;

    static void loadTable(String path) throws IOException {
        byte[] all = Files.readAllBytes(Paths.get(path));
        ByteBuffer bb = ByteBuffer.wrap(all).order(ByteOrder.LITTLE_ENDIAN);
        byte[] magic = new byte[8]; bb.get(magic);
        n = bb.getInt(); k = bb.getInt(); bb.getInt();  // 4-byte zero header word
        accept = new byte[n];
        trans = new int[n * k];
        for (int s = 0; s < n; ++s) {
            accept[s] = (byte)(bb.getInt() != 0 ? 1 : 0);
            for (int c = 0; c < k; ++c) trans[s * k + c] = bb.getInt();
        }
    }

    static void loadCorpus(String path) throws IOException {
        byte[] all = Files.readAllBytes(Paths.get(path));
        ByteBuffer bb = ByteBuffer.wrap(all).order(ByteOrder.LITTLE_ENDIAN);
        byte[] magic = new byte[8]; bb.get(magic);
        int count = bb.getInt();
        keys = new byte[count][];
        corpusBytes = 0;
        for (int i = 0; i < count; ++i) {
            int len = bb.getShort() & 0xFFFF;
            byte[] w = new byte[len];
            bb.get(w);
            keys[i] = w;
            corpusBytes += len;
        }
    }

    static String scenario(String path) {
        String b = new File(path).getName();
        return b.endsWith(".bin") ? b.substring(0, b.length() - 4) : b;
    }

    // ---------- Lucene ----------
    static org.apache.lucene.util.automaton.Automaton buildLucene() {
        org.apache.lucene.util.automaton.Automaton a = new org.apache.lucene.util.automaton.Automaton();
        for (int s = 0; s < n; ++s) a.createState();
        for (int s = 0; s < n; ++s) {
            if (accept[s] != 0) a.setAccept(s, true);
            for (int c = 0; c < k; ++c) {
                int t = trans[s * k + c];
                if (t != -1) a.addTransition(s, t, c);
            }
            a.finishState();
        }
        return a;
    }

    static org.apache.lucene.util.automaton.Automaton minLucene(org.apache.lucene.util.automaton.Automaton a) {
        return org.apache.lucene.util.automaton.MinimizationOperations.minimize(a, Integer.MAX_VALUE);
    }

    // ---------- brics ----------
    static dk.brics.automaton.Automaton buildBrics() {
        dk.brics.automaton.Automaton a = new dk.brics.automaton.Automaton();
        dk.brics.automaton.State[] st = new dk.brics.automaton.State[n];
        for (int s = 0; s < n; ++s) st[s] = new dk.brics.automaton.State();
        a.setInitialState(st[0]);
        for (int s = 0; s < n; ++s) {
            if (accept[s] != 0) st[s].setAccept(true);
            for (int c = 0; c < k; ++c) {
                int t = trans[s * k + c];
                if (t != -1) st[s].addTransition(new dk.brics.automaton.Transition((char) c, st[t]));
            }
        }
        return a;
    }

    static double nowMs() { return System.nanoTime() / 1e6; }

    static void report(String impl, String sc, String repr, int statesOut, long transOut,
                       double ms, long accepted) {
        System.out.printf("impl=%s scenario=minimize states_in=%d run=0 states_out=%d wall_ms=%.3f transitions_out=%d%n",
                impl, n, statesOut, ms, transOut);
        System.out.printf("SIZE impl=%s repr=%s scenario=%s states=%d transitions=%d%n",
                impl, repr, sc, statesOut, transOut);
    }

    public static void main(String[] args) throws Exception {
        if (args.length < 3) {
            System.err.println("usage: bench_java lucene|brics TABLE CORPUS [runs]");
            System.exit(1);
        }
        String impl = args[0];
        loadTable(args[1]);
        loadCorpus(args[2]);
        int runs = args.length > 3 ? Integer.parseInt(args[3]) : 5;
        String sc = scenario(args[1]);

        if (impl.equals("lucene")) {
            for (int i = 0; i < 2; ++i) minLucene(buildLucene());
            double best = Double.MAX_VALUE;
            org.apache.lucene.util.automaton.Automaton m = null;
            long base = heapAfterGc(), peakExtra = 0;
            for (int i = 0; i < runs; ++i) {
                org.apache.lucene.util.automaton.Automaton a = buildLucene();
                HeapSampler hs = new HeapSampler(); hs.start();
                double t0 = nowMs();
                org.apache.lucene.util.automaton.Automaton r = minLucene(a);
                double dt = nowMs() - t0;
                hs.stopIt(); try { hs.join(); } catch (InterruptedException e) {}
                if (hs.peak() - base > peakExtra) peakExtra = hs.peak() - base;
                if (dt < best) { best = dt; m = r; }
            }
            long memBytes = m.ramBytesUsed();
            long rssKb = peakRssKb();
            org.apache.lucene.util.automaton.ByteRunAutomaton run =
                    new org.apache.lucene.util.automaton.ByteRunAutomaton(m, true, Integer.MAX_VALUE);
            long acc = 0;
            for (int i = 0; i < 2; ++i) {
                acc = 0;
                for (byte[] w : keys) {
                    int st = 0;
                    for (byte b : w) { st = run.step(st, b & 0xFF); if (st < 0) break; }
                    if (st >= 0 && run.isAccept(st)) ++acc;
                }
            }
            double bestM = Double.MAX_VALUE;
            for (int r = 0; r < runs; ++r) {
                long a2 = 0; double t0 = nowMs();
                for (byte[] w : keys) {
                    int st = 0;
                    for (byte b : w) { st = run.step(st, b & 0xFF); if (st < 0) break; }
                    if (st >= 0 && run.isAccept(st)) ++a2;
                }
                double dt = nowMs() - t0;
                if (dt < bestM) { bestM = dt; acc = a2; }
            }
            System.out.printf("SIZE impl=%s repr=byte_run scenario=%s states=%d transitions=%d mem_bytes=%d peak_extra_bytes=%d rss_peak_kb=%d%n",
                    impl, sc, m.getNumStates(), m.getNumTransitions(), memBytes, peakExtra, rssKb);
            report(impl, sc, "byte_run", m.getNumStates(), m.getNumTransitions(), best, 0);
            System.out.printf("MATCH impl=%s repr=byte_run scenario=%s keys=%d bytes=%d wall_ms=%.3f ns_per_key=%.2f accepted=%d%n",
                    impl, sc, keys.length, corpusBytes, bestM, bestM * 1e6 / keys.length, acc);
        } else {
            dk.brics.automaton.Automaton.setMinimization(dk.brics.automaton.Automaton.MINIMIZE_HOPCROFT);
            for (int i = 0; i < 2; ++i) { dk.brics.automaton.Automaton a = buildBrics(); a.minimize(); }
            double best = Double.MAX_VALUE;
            dk.brics.automaton.Automaton m = null;
            long base = heapAfterGc(), peakExtra = 0;
            for (int i = 0; i < runs; ++i) {
                dk.brics.automaton.Automaton a = buildBrics();
                HeapSampler hs = new HeapSampler(); hs.start();
                double t0 = nowMs();
                a.minimize();
                double dt = nowMs() - t0;
                hs.stopIt(); try { hs.join(); } catch (InterruptedException e) {}
                if (hs.peak() - base > peakExtra) peakExtra = hs.peak() - base;
                if (dt < best) { best = dt; m = a; }
            }
            long memBytes = heapAfterGc() - base;
            long rssKb = peakRssKb();
            long transOut = 0;
            for (dk.brics.automaton.State s : m.getStates()) transOut += s.getTransitions().size();
            long acc = 0;
            double bestM = Double.MAX_VALUE;
            for (int r = 0; r < runs; ++r) {
                long a2 = 0; double t0 = nowMs();
                for (byte[] w : keys) if (m.run(new String(w, StandardCharsets.ISO_8859_1))) ++a2;
                double dt = nowMs() - t0;
                if (dt < bestM) { bestM = dt; acc = a2; }
            }
            System.out.printf("SIZE impl=%s repr=automaton scenario=%s states=%d transitions=%d mem_bytes=%d peak_extra_bytes=%d rss_peak_kb=%d%n",
                    impl, sc, m.getStates().size(), transOut, memBytes, peakExtra, rssKb);
            report(impl, sc, "automaton", m.getStates().size(), transOut, best, 0);
            System.out.printf("MATCH impl=%s repr=automaton scenario=%s keys=%d bytes=%d wall_ms=%.3f ns_per_key=%.2f accepted=%d%n",
                    impl, sc, keys.length, corpusBytes, bestM, bestM * 1e6 / keys.length, acc);
        }
    }
}

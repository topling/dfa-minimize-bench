import java.io.*;
import java.nio.*;
import java.util.*;
import net.automatalib.alphabet.Alphabet;
import net.automatalib.alphabet.impl.Alphabets;
import net.automatalib.automaton.fsa.impl.CompactDFA;
import net.automatalib.util.automaton.minimizer.HopcroftMinimizer;

// AutomataLib harness: builds a CompactDFA from the neutral table and calls
// HopcroftMinimizer.minimizePartialDFA(). Requires automata-api/core/util and
// automata-commons-{util,smartcollections} 13.0.0 jars on the classpath.
public class AutomataLibBench {
    static class HeapSampler extends Thread {
        volatile boolean stop=false; long peak=0;
        public void run(){ while(!stop){ long u=Runtime.getRuntime().totalMemory()-Runtime.getRuntime().freeMemory(); if(u>peak)peak=u; try{Thread.sleep(1);}catch(InterruptedException e){} } }
    }
    static long used(){ return Runtime.getRuntime().totalMemory()-Runtime.getRuntime().freeMemory(); }
    static final int NOTRANS = 0xFFFFFFFF;
    static void readFully(InputStream in, byte[] b, int n) throws IOException {
        int off=0; while(off<n){ int r=in.read(b,off,n-off); if(r<0) throw new EOFException(); off+=r; }
    }
    static int readUShortLE(InputStream in) throws IOException {
        byte[] b=new byte[2]; if(in.read(b)!=2) throw new EOFException();
        return (b[0]&255)|((b[1]&255)<<8);
    }
    static int readIntLE(InputStream in) throws IOException {
        byte[] b=new byte[4]; if(in.read(b)!=4) throw new EOFException();
        return (b[0]&255)|((b[1]&255)<<8)|((b[2]&255)<<16)|((b[3]&255)<<24);
    }
    static void run(int n,int k,int[] acc,int[] tr,String corpusPath) throws IOException {
        Alphabet<Integer> alpha = Alphabets.integers(0, k-1);
        CompactDFA<Integer> dfa = new CompactDFA<>(alpha);
        for (int s=0;s<n;s++) dfa.addState(acc[s]!=0);
        dfa.setInitialState(0);
        for (int s=0;s<n;s++) for(int c=0;c<k;c++){ int d=tr[s*k+c]; if(d!=NOTRANS) dfa.setTransition(s,c,d); }
        for (int r=0;r<2;r++) HopcroftMinimizer.minimizePartialDFA(dfa, alpha);
        long best=Long.MAX_VALUE; int out=0; long peakExtra=0; long base=0;
        for (int r=0;r<3;r++){
            System.gc(); try{Thread.sleep(30);}catch(InterruptedException e){}
            base=used();
            HeapSampler hs=new HeapSampler(); hs.start();
            long t0=System.nanoTime();
            CompactDFA<Integer> m = HopcroftMinimizer.minimizePartialDFA(dfa, alpha);
            long dt=System.nanoTime()-t0;
            hs.stop=true; try{hs.join();}catch(InterruptedException e){}
            if(hs.peak-base>peakExtra) peakExtra=hs.peak-base;
            if(dt<best){best=dt;out=m.size();}
        }
        System.out.printf("impl=automatalib scenario=fsm_minimize states_in=%d states_out=%d wall_ms=%.3f peak_extra_bytes=%d%n", n, out, best/1e6, peakExtra);
        if (corpusPath != null) {
            ArrayList<byte[]> keys = loadCorpus(corpusPath);
            CompactDFA<Integer> mm = HopcroftMinimizer.minimizePartialDFA(dfa, alpha);
            long aacc=0; double bestM=Double.MAX_VALUE;
            for (int r=0;r<16;r++){
                long a2=0; long t0=System.nanoTime();
                for (byte[] w: keys) { int st=0; boolean ok=true;
                    for (byte b: w) { Integer nx=mm.getTransition(st, (int)(b & 0xFF)); if(nx==null){ok=false;break;} st=nx.intValue(); }
                    if(ok && mm.isAccepting(st)) ++a2;
                }
                double dt=(System.nanoTime()-t0)/1e6; if(dt<bestM){bestM=dt;aacc=a2;}
                if(bestM>100) break;
            }
            System.out.printf("MATCH impl=automatalib repr=compactdfa keys=%d wall_ms=%.3f ns_per_key=%.2f accepted=%d%n", keys.size(), bestM, bestM*1e6/keys.size(), aacc);
            System.gc(); try{Thread.sleep(30);}catch(InterruptedException e){}
            long b0=used(); CompactDFA<Integer> cp = new CompactDFA<>(mm); long b1=used();
            System.out.printf("SIZE impl=automatalib repr=compactdfa states=%d mem_bytes=%d%n", cp.size(), b1-b0);
        }
    }
    static ArrayList<byte[]> loadCorpus(String path) throws IOException {
        try (InputStream in=new BufferedInputStream(new FileInputStream(path))) {
            byte[] m=new byte[8]; readFully(in,m,8);
            int count=readIntLE(in); ArrayList<byte[]> keys=new ArrayList<>(count);
            for(int i=0;i<count;i++){ int len=readUShortLE(in); byte[] b=new byte[len]; readFully(in,b,len); keys.add(b); }
            return keys;
        }
    }
    public static void main(String[] args) throws Exception {
        try (InputStream raw = new BufferedInputStream(new FileInputStream(args[0]), 1<<20)) {
            byte[] magic = new byte[8]; readFully(raw, magic, 8);
            int n = readIntLE(raw), k = readIntLE(raw), hdr = readIntLE(raw);
            int[] acc = new int[n];
            int[] tr = new int[(int)((long)n*k)];
            int rec = 4 + 4*k, per = 4096, bufLen = rec*per;
            byte[] buf = new byte[bufLen];
            int s = 0;
            while (s < n) {
                int cnt = Math.min(per, n-s), need = cnt*rec;
                readFully(raw, buf, need);
                ByteBuffer bb = ByteBuffer.wrap(buf, 0, need).order(ByteOrder.LITTLE_ENDIAN);
                for (int i=0;i<cnt;i++) {
                    int st = s+i; acc[st]=bb.getInt();
                    for (int c=0;c<k;c++) tr[(int)((long)st*k+c)] = bb.getInt();
                }
                s += cnt;
            }
            run(n,k,acc,tr,args.length>1?args[1]:null);
        }
    }
}

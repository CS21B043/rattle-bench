// Levenshtein distance benchmark in Java. See ../SPEC.md.
//
//   naive      a full (m+1) x (n+1) table per pair
//   tworow     two rows per pair
//   optimized  Myers' bit-parallel algorithm in Hyyrö's block form, 64 cells per long,
//              and the pairs shared over THREADS threads

import java.util.Arrays;
import java.util.concurrent.ForkJoinPool;
import java.util.stream.IntStream;

public class Lev {
    static long seed = 42;

    static int nextValue(int k) {
        seed = (seed * 1103515245L + 12345L) % 2147483648L;
        return (int) ((seed >> 16) % k);
    }

    static byte[][] strs;
    static int threads = 1;
    static ForkJoinPool pool;

    static int naive(byte[] a, byte[] b) {
        int m = a.length, n = b.length, w = n + 1;
        int[] d = new int[(m + 1) * w];
        for (int i = 0; i <= m; i++) d[i * w] = i;
        for (int j = 0; j <= n; j++) d[j] = j;
        for (int i = 1; i <= m; i++)
            for (int j = 1; j <= n; j++) {
                int cost = a[i - 1] != b[j - 1] ? 1 : 0;
                d[i * w + j] = Math.min(Math.min(d[(i - 1) * w + j] + 1, d[i * w + j - 1] + 1), d[(i - 1) * w + j - 1] + cost);
            }
        return d[m * w + n];
    }

    static int tworow(byte[] a, byte[] b) {
        int n = b.length;
        int[] prev = new int[n + 1], cur = new int[n + 1];
        for (int j = 0; j <= n; j++) prev[j] = j;
        for (int i = 1; i <= a.length; i++) {
            cur[0] = i;
            byte x = a[i - 1];
            for (int j = 1; j <= n; j++) {
                int cost = x != b[j - 1] ? 1 : 0;
                cur[j] = Math.min(Math.min(prev[j] + 1, cur[j - 1] + 1), prev[j - 1] + cost);
            }
            int[] t = prev; prev = cur; cur = t;
        }
        return prev[n];
    }

    // ---- optimized ------------------------------------------------------------------------

    // peq[s][w * 4 + c]: where letter c occurs in word w of string s
    static long[][] buildPeq() {
        long[][] peq = new long[strs.length][];
        for (int s = 0; s < strs.length; s++) {
            byte[] str = strs[s];
            long[] p = new long[((str.length + 63) / 64) * 4];
            for (int i = 0; i < str.length; i++) p[(i / 64) * 4 + str[i]] |= 1L << (i % 64);
            peq[s] = p;
        }
        return peq;
    }

    static int myers(long[] eq, int m, byte[] b, long[] vp, long[] vn) {
        int words = (m + 63) / 64, score = m;
        long last = 1L << ((m - 1) % 64);
        Arrays.fill(vp, 0, words, -1L);
        Arrays.fill(vn, 0, words, 0L);
        for (byte c : b) {
            long hpCarry = 1, hnCarry = 0; // the top row counts up by one
            for (int w = 0; w < words; w++) {
                long x = eq[w * 4 + c] | hnCarry, vP = vp[w], vN = vn[w];
                long d0 = (((x & vP) + vP) ^ vP) | x | vN;
                long hp = vN | ~(d0 | vP), hn = d0 & vP;
                long hpIn = hpCarry, hnIn = hnCarry;
                if (w + 1 < words) { hpCarry = hp >>> 63; hnCarry = hn >>> 63; }
                else { hpCarry = (hp & last) != 0 ? 1 : 0; hnCarry = (hn & last) != 0 ? 1 : 0; }
                hp = (hp << 1) | hpIn;
                hn = (hn << 1) | hnIn;
                vp[w] = hn | ~(d0 | hp);
                vn[w] = hp & d0;
            }
            score += (int) (hpCarry - hnCarry);
        }
        return score;
    }

    static long rows(long[][] peq, int t) {
        long sum = 0;
        long[] vp = new long[8], vn = new long[8];
        for (int i = t; i < strs.length; i += threads) // rows dealt round-robin, to balance the triangle
            for (int j = i + 1; j < strs.length; j++) sum += myers(peq[i], strs[i].length, strs[j], vp, vn);
        return sum;
    }

    static long optimized() {
        long[][] peq = buildPeq();
        if (threads == 1) return rows(peq, 0);
        return pool.submit(() -> IntStream.range(0, threads).parallel().mapToLong(t -> rows(peq, t)).sum()).join();
    }

    static long run(String variant) {
        if (variant.equals("optimized")) return optimized();
        long sum = 0;
        boolean full = variant.equals("naive");
        for (int i = 0; i < strs.length; i++)
            for (int j = i + 1; j < strs.length; j++) sum += full ? naive(strs[i], strs[j]) : tworow(strs[i], strs[j]);
        return sum;
    }

    public static void main(String[] args) {
        if (args.length != 3) { System.err.println("usage: Lev naive|tworow|optimized N REPS"); System.exit(2); }
        String variant = args[0];
        int count = Integer.parseInt(args[1]), reps = Integer.parseInt(args[2]);
        if (!Arrays.asList("naive", "tworow", "optimized").contains(variant)) { System.err.println("unknown variant " + variant); System.exit(2); }
        if (count < 2 || reps < 1) { System.err.println("need N >= 2 and REPS >= 1"); System.exit(2); }
        if (variant.equals("optimized")) {
            String t = System.getenv("THREADS");
            threads = Math.max(1, Math.min(256, t != null ? Integer.parseInt(t) : Runtime.getRuntime().availableProcessors()));
            pool = new ForkJoinPool(threads);
        }

        strs = new byte[count][];
        for (int i = 0; i < count; i++) {
            int len = 100 + nextValue(401);
            strs[i] = new byte[len];
            for (int k = 0; k < len; k++) strs[i][k] = (byte) nextValue(4);
        }
        long cells = 0;
        for (int i = 0; i < count; i++)
            for (int j = i + 1; j < count; j++) cells += (long) strs[i].length * strs[j].length;

        // Warm-up: repeat for at least one second, so that the JIT has compiled the kernel.
        long warm = System.nanoTime(), checksum;
        do checksum = run(variant); while (System.nanoTime() - warm < 1_000_000_000L);
        double[] times = new double[reps];
        for (int r = 0; r < reps; r++) {
            long start = System.nanoTime();
            checksum = run(variant);
            times[r] = (System.nanoTime() - start) / 1e6;
        }
        Arrays.sort(times);
        double median = reps % 2 == 1 ? times[reps / 2] : (times[reps / 2 - 1] + times[reps / 2]) / 2;
        String label = System.getenv().getOrDefault("LANG_LABEL", "java");
        System.out.printf("RESULT lang=%s variant=%s n=%d reps=%d threads=%d work=%d min_ms=%.3f median_ms=%.3f checksum=%d%n",
                label, variant, count, reps, threads, cells, times[0], median, checksum);
        if (pool != null) pool.shutdown();
    }
}

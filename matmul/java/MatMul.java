// Matrix multiplication benchmark in Java. See ../SPEC.md.
//
//   naive      i, j, k order
//   reordered  i, k, j order
//   optimized  packed B panels, cache blocking, a 4x16 register-blocked micro-kernel written with
//              the Vector API (jdk.incubator.vector), and THREADS worker threads (default: all cores)
//
// Build and run with --add-modules jdk.incubator.vector.

import java.util.Arrays;
import java.util.concurrent.ForkJoinPool;
import java.util.stream.IntStream;
import jdk.incubator.vector.IntVector;
import jdk.incubator.vector.VectorSpecies;

public class MatMul {
    static long seed = 42;

    static int nextValue() {
        seed = (seed * 1103515245L + 12345L) % 2147483648L;
        return (int) ((seed >> 16) % 1000);
    }

    static void naive(int[] a, int[] b, int[] c, int n) {
        for (int i = 0; i < n; i++)
            for (int j = 0; j < n; j++) {
                int sum = 0;
                for (int k = 0; k < n; k++) sum += a[i * n + k] * b[k * n + j];
                c[i * n + j] = sum;
            }
    }

    static void reordered(int[] a, int[] b, int[] c, int n) {
        Arrays.fill(c, 0);
        for (int i = 0; i < n; i++)
            for (int k = 0; k < n; k++) {
                int x = a[i * n + k];
                for (int j = 0; j < n; j++) c[i * n + j] += x * b[k * n + j];
            }
    }

    // ---- optimized ------------------------------------------------------------------------

    static final int MR = 4, NR = 16, KC = 256;
    static final VectorSpecies<Integer> S256 = IntVector.SPECIES_256;
    static final boolean WIDE = IntVector.SPECIES_PREFERRED.length() >= 8;
    static int threads = 1;
    static ForkJoinPool pool;
    static int[] packed;

    // C[i..i+4)[j..j+16) += A[i..i+4)[kb..kb+kc) * panel, with two 8-lane vectors per row.
    static void microVector(int[] a, int[] p, int po, int[] c, int i, int j, int kb, int kc, int n) {
        int c0 = i * n + j, c1 = c0 + n, c2 = c1 + n, c3 = c2 + n;
        IntVector v00 = IntVector.fromArray(S256, c, c0), v01 = IntVector.fromArray(S256, c, c0 + 8);
        IntVector v10 = IntVector.fromArray(S256, c, c1), v11 = IntVector.fromArray(S256, c, c1 + 8);
        IntVector v20 = IntVector.fromArray(S256, c, c2), v21 = IntVector.fromArray(S256, c, c2 + 8);
        IntVector v30 = IntVector.fromArray(S256, c, c3), v31 = IntVector.fromArray(S256, c, c3 + 8);
        int a0 = i * n + kb, a1 = a0 + n, a2 = a1 + n, a3 = a2 + n;
        for (int k = 0; k < kc; k++) {
            IntVector b0 = IntVector.fromArray(S256, p, po + k * NR);
            IntVector b1 = IntVector.fromArray(S256, p, po + k * NR + 8);
            int x;
            x = a[a0 + k]; v00 = v00.add(b0.mul(x)); v01 = v01.add(b1.mul(x));
            x = a[a1 + k]; v10 = v10.add(b0.mul(x)); v11 = v11.add(b1.mul(x));
            x = a[a2 + k]; v20 = v20.add(b0.mul(x)); v21 = v21.add(b1.mul(x));
            x = a[a3 + k]; v30 = v30.add(b0.mul(x)); v31 = v31.add(b1.mul(x));
        }
        v00.intoArray(c, c0); v01.intoArray(c, c0 + 8);
        v10.intoArray(c, c1); v11.intoArray(c, c1 + 8);
        v20.intoArray(c, c2); v21.intoArray(c, c2 + 8);
        v30.intoArray(c, c3); v31.intoArray(c, c3 + 8);
    }

    // The same without the Vector API, for processors whose vectors are narrower than 8 lanes.
    static void microScalar(int[] a, int[] p, int po, int[] c, int i, int j, int kb, int kc, int n) {
        int[] acc = new int[MR * NR];
        for (int r = 0; r < MR; r++) System.arraycopy(c, (i + r) * n + j, acc, r * NR, NR);
        for (int k = 0; k < kc; k++)
            for (int r = 0; r < MR; r++) {
                int x = a[(i + r) * n + kb + k];
                for (int q = 0; q < NR; q++) acc[r * NR + q] += x * p[po + k * NR + q];
            }
        for (int r = 0; r < MR; r++) System.arraycopy(acc, r * NR, c, (i + r) * n + j, NR);
    }

    static void work(int[] a, int[] c, int n, int rowBegin, int rowEnd) {
        int panels = n / NR;
        for (int kb = 0; kb < n; kb += KC) {
            int kc = Math.min(KC, n - kb);
            for (int p = 0; p < panels; p++) {
                int po = (p * n + kb) * NR;
                for (int i = rowBegin; i < rowEnd; i += MR) {
                    if (WIDE) microVector(a, packed, po, c, i, p * NR, kb, kc, n);
                    else microScalar(a, packed, po, c, i, p * NR, kb, kc, n);
                }
            }
        }
    }

    static void optimized(int[] a, int[] b, int[] c, int n) {
        int panels = n / NR, fullCols = panels * NR, fullRows = n - n % MR, blocks = fullRows / MR;
        Arrays.fill(c, 0);
        for (int p = 0; p < panels; p++)
            for (int k = 0; k < n; k++) System.arraycopy(b, k * n + p * NR, packed, (p * n + k) * NR, NR);
        if (threads == 1) {
            work(a, c, n, 0, fullRows);
        } else {
            pool.submit(() -> IntStream.range(0, threads).parallel().forEach(t ->
                    work(a, c, n, (int) ((long) blocks * t / threads) * MR, (int) ((long) blocks * (t + 1) / threads) * MR)))
                .join();
        }
        // Edges that don't fill a micro-kernel, if N isn't a multiple of 16 or of 4.
        for (int i = 0; i < n; i++)
            for (int j = i < fullRows ? fullCols : 0; j < n; j++) {
                int sum = 0;
                for (int k = 0; k < n; k++) sum += a[i * n + k] * b[k * n + j];
                c[i * n + j] = sum;
            }
    }

    // ---- driver ---------------------------------------------------------------------------

    static void run(String variant, int[] a, int[] b, int[] c, int n) {
        switch (variant) {
            case "naive" -> naive(a, b, c, n);
            case "reordered" -> reordered(a, b, c, n);
            default -> optimized(a, b, c, n);
        }
    }

    public static void main(String[] args) {
        if (args.length != 3) { System.err.println("usage: MatMul naive|reordered|optimized N REPS"); System.exit(2); }
        String variant = args[0];
        int n = Integer.parseInt(args[1]), reps = Integer.parseInt(args[2]);
        if (!Arrays.asList("naive", "reordered", "optimized").contains(variant)) { System.err.println("unknown variant " + variant); System.exit(2); }
        if (n < 1 || n > 2048 || reps < 1) { System.err.println("need 1 <= N <= 2048 and REPS >= 1"); System.exit(2); }
        if (variant.equals("optimized")) {
            String t = System.getenv("THREADS");
            threads = Math.max(1, Math.min(256, t != null ? Integer.parseInt(t) : Runtime.getRuntime().availableProcessors()));
            pool = new ForkJoinPool(threads);
        }

        int[] a = new int[n * n], b = new int[n * n], c = new int[n * n];
        packed = new int[n * n];
        for (int i = 0; i < n * n; i++) a[i] = nextValue();
        for (int i = 0; i < n * n; i++) b[i] = nextValue();

        // Warm-up: repeat for at least one second, so that the JIT has compiled the kernel.
        long warm = System.nanoTime();
        do run(variant, a, b, c, n); while (System.nanoTime() - warm < 1_000_000_000L);
        double[] times = new double[reps];
        for (int r = 0; r < reps; r++) {
            long start = System.nanoTime();
            run(variant, a, b, c, n);
            times[r] = (System.nanoTime() - start) / 1e6;
        }
        long checksum = 0;
        for (int x : c) checksum += x;
        Arrays.sort(times);
        double median = reps % 2 == 1 ? times[reps / 2] : (times[reps / 2 - 1] + times[reps / 2]) / 2;
        String label = System.getenv().getOrDefault("LANG_LABEL", "java");
        System.out.printf("RESULT lang=%s variant=%s n=%d reps=%d threads=%d min_ms=%.3f median_ms=%.3f checksum=%d%n",
                label, variant, n, reps, threads, times[0], median, checksum);
        if (pool != null) pool.shutdown();
    }
}

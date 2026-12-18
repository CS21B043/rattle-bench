// Matrix multiplication benchmark in Java. See ../SPEC.md.

import java.util.Arrays;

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

    static void run(String variant, int[] a, int[] b, int[] c, int n) {
        if (variant.equals("naive")) naive(a, b, c, n);
        else reordered(a, b, c, n);
    }

    public static void main(String[] args) {
        if (args.length != 3) { System.err.println("usage: MatMul naive|reordered N REPS"); System.exit(2); }
        String variant = args[0];
        int n = Integer.parseInt(args[1]), reps = Integer.parseInt(args[2]);
        if (!variant.equals("naive") && !variant.equals("reordered")) { System.err.println("unknown variant " + variant); System.exit(2); }
        if (n < 1 || n > 2048 || reps < 1) { System.err.println("need 1 <= N <= 2048 and REPS >= 1"); System.exit(2); }

        int[] a = new int[n * n], b = new int[n * n], c = new int[n * n];
        for (int i = 0; i < n * n; i++) a[i] = nextValue();
        for (int i = 0; i < n * n; i++) b[i] = nextValue();

        run(variant, a, b, c, n); // warm-up, which also lets the JIT compile the kernel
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
        System.out.printf("RESULT lang=%s variant=%s n=%d reps=%d min_ms=%.3f median_ms=%.3f checksum=%d%n",
                label, variant, n, reps, times[0], median, checksum);
    }
}

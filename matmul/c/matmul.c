// Matrix multiplication benchmark in C. See ../SPEC.md.
#define _POSIX_C_SOURCE 199309L
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static uint64_t seed = 42;

static int32_t next_value(void) {
    seed = (seed * 1103515245u + 12345u) % 2147483648u;
    return (int32_t)((seed >> 16) % 1000);
}

static double now_ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}

static void naive(const int32_t *restrict a, const int32_t *restrict b, int32_t *restrict c, size_t n) {
    for (size_t i = 0; i < n; i++)
        for (size_t j = 0; j < n; j++) {
            int32_t sum = 0;
            for (size_t k = 0; k < n; k++) sum += a[i * n + k] * b[k * n + j];
            c[i * n + j] = sum;
        }
}

static void reordered(const int32_t *restrict a, const int32_t *restrict b, int32_t *restrict c, size_t n) {
    memset(c, 0, n * n * sizeof *c);
    for (size_t i = 0; i < n; i++)
        for (size_t k = 0; k < n; k++) {
            int32_t x = a[i * n + k];
            for (size_t j = 0; j < n; j++) c[i * n + j] += x * b[k * n + j];
        }
}

static int compare(const void *x, const void *y) {
    double d = *(const double *)x - *(const double *)y;
    return (d > 0) - (d < 0);
}

int main(int argc, char **argv) {
    if (argc != 4) { fprintf(stderr, "usage: %s naive|reordered N REPS\n", argv[0]); return 2; }
    const char *variant = argv[1];
    size_t n = strtoul(argv[2], NULL, 10);
    int reps = atoi(argv[3]);
    void (*kernel)(const int32_t *, const int32_t *, int32_t *, size_t);
    if (strcmp(variant, "naive") == 0) kernel = naive;
    else if (strcmp(variant, "reordered") == 0) kernel = reordered;
    else { fprintf(stderr, "unknown variant %s\n", variant); return 2; }
    if (n < 1 || n > 2048 || reps < 1) { fprintf(stderr, "need 1 <= N <= 2048 and REPS >= 1\n"); return 2; }

    int32_t *a = malloc(n * n * sizeof *a), *b = malloc(n * n * sizeof *b), *c = malloc(n * n * sizeof *c);
    double *times = malloc(reps * sizeof *times);
    if (!a || !b || !c || !times) { fprintf(stderr, "out of memory\n"); return 1; }
    for (size_t i = 0; i < n * n; i++) a[i] = next_value();
    for (size_t i = 0; i < n * n; i++) b[i] = next_value();

    kernel(a, b, c, n);  // warm-up
    for (int r = 0; r < reps; r++) {
        double start = now_ms();
        kernel(a, b, c, n);
        times[r] = now_ms() - start;
    }
    int64_t checksum = 0;
    for (size_t i = 0; i < n * n; i++) checksum += c[i];
    qsort(times, reps, sizeof *times, compare);
    double median = reps % 2 ? times[reps / 2] : (times[reps / 2 - 1] + times[reps / 2]) / 2;
    printf("RESULT lang=%s variant=%s n=%zu reps=%d min_ms=%.3f median_ms=%.3f checksum=%lld\n",
           getenv("LANG_LABEL") ? getenv("LANG_LABEL") : "c", variant, n, reps, times[0], median,
           (long long)checksum);
    return 0;
}

// Matrix multiplication benchmark in C. See ../SPEC.md.
//
//   naive      i, j, k order
//   reordered  i, k, j order
//   optimized  packed B panels, cache blocking, a 4x16 register-blocked micro-kernel
//              (AVX2 or NEON intrinsics where available), and one thread per core (pthreads)
#define _DEFAULT_SOURCE
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#ifdef __AVX2__
#include <immintrin.h>
#elif defined(__ARM_NEON)
#include <arm_neon.h>
#endif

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

// ---- optimized ----------------------------------------------------------------------------

#define MR 4    // rows of C per micro-kernel
#define NR 16   // columns of C per micro-kernel: two 8-lane AVX2 vectors
#define KC 256  // depth of a block: a 4 x KC slice of A and a KC x 16 slice of a B panel fit in L1

static int threads = 1;
static int32_t *packed;  // B, as n/NR panels; panel p holds B[k][p*NR .. p*NR+NR) for each k in turn

// C[0..4)[0..16) += A[0..4)[0..kc) * P[0..kc)[0..16), with row strides of n for A and C.
static inline void micro(const int32_t *restrict a, const int32_t *restrict p, int32_t *restrict c,
                         size_t n, size_t kc) {
#ifdef __AVX2__
    __m256i c00 = _mm256_loadu_si256((const __m256i *)(c + 0 * n)), c01 = _mm256_loadu_si256((const __m256i *)(c + 0 * n + 8));
    __m256i c10 = _mm256_loadu_si256((const __m256i *)(c + 1 * n)), c11 = _mm256_loadu_si256((const __m256i *)(c + 1 * n + 8));
    __m256i c20 = _mm256_loadu_si256((const __m256i *)(c + 2 * n)), c21 = _mm256_loadu_si256((const __m256i *)(c + 2 * n + 8));
    __m256i c30 = _mm256_loadu_si256((const __m256i *)(c + 3 * n)), c31 = _mm256_loadu_si256((const __m256i *)(c + 3 * n + 8));
    for (size_t k = 0; k < kc; k++) {
        __m256i b0 = _mm256_loadu_si256((const __m256i *)(p + k * NR));
        __m256i b1 = _mm256_loadu_si256((const __m256i *)(p + k * NR + 8));
        __m256i x;
        x = _mm256_set1_epi32(a[0 * n + k]);
        c00 = _mm256_add_epi32(c00, _mm256_mullo_epi32(x, b0)); c01 = _mm256_add_epi32(c01, _mm256_mullo_epi32(x, b1));
        x = _mm256_set1_epi32(a[1 * n + k]);
        c10 = _mm256_add_epi32(c10, _mm256_mullo_epi32(x, b0)); c11 = _mm256_add_epi32(c11, _mm256_mullo_epi32(x, b1));
        x = _mm256_set1_epi32(a[2 * n + k]);
        c20 = _mm256_add_epi32(c20, _mm256_mullo_epi32(x, b0)); c21 = _mm256_add_epi32(c21, _mm256_mullo_epi32(x, b1));
        x = _mm256_set1_epi32(a[3 * n + k]);
        c30 = _mm256_add_epi32(c30, _mm256_mullo_epi32(x, b0)); c31 = _mm256_add_epi32(c31, _mm256_mullo_epi32(x, b1));
    }
    _mm256_storeu_si256((__m256i *)(c + 0 * n), c00); _mm256_storeu_si256((__m256i *)(c + 0 * n + 8), c01);
    _mm256_storeu_si256((__m256i *)(c + 1 * n), c10); _mm256_storeu_si256((__m256i *)(c + 1 * n + 8), c11);
    _mm256_storeu_si256((__m256i *)(c + 2 * n), c20); _mm256_storeu_si256((__m256i *)(c + 2 * n + 8), c21);
    _mm256_storeu_si256((__m256i *)(c + 3 * n), c30); _mm256_storeu_si256((__m256i *)(c + 3 * n + 8), c31);
#elif defined(__ARM_NEON)
    // 16 accumulators of 4 lanes: a 4x16 block of C in registers.
    int32x4_t acc[MR][4];
    for (int r = 0; r < MR; r++)
        for (int q = 0; q < 4; q++) acc[r][q] = vld1q_s32(c + r * n + 4 * q);
    for (size_t k = 0; k < kc; k++) {
        int32x4_t b0 = vld1q_s32(p + k * NR), b1 = vld1q_s32(p + k * NR + 4);
        int32x4_t b2 = vld1q_s32(p + k * NR + 8), b3 = vld1q_s32(p + k * NR + 12);
        for (int r = 0; r < MR; r++) {
            int32_t x = a[r * n + k];
            acc[r][0] = vmlaq_n_s32(acc[r][0], b0, x);
            acc[r][1] = vmlaq_n_s32(acc[r][1], b1, x);
            acc[r][2] = vmlaq_n_s32(acc[r][2], b2, x);
            acc[r][3] = vmlaq_n_s32(acc[r][3], b3, x);
        }
    }
    for (int r = 0; r < MR; r++)
        for (int q = 0; q < 4; q++) vst1q_s32(c + r * n + 4 * q, acc[r][q]);
#else
    // Fixed-size loops that the compiler vectorizes for the target.
    int32_t acc[MR][NR];
    for (int r = 0; r < MR; r++)
        for (int j = 0; j < NR; j++) acc[r][j] = c[r * n + j];
    for (size_t k = 0; k < kc; k++)
        for (int r = 0; r < MR; r++) {
            int32_t x = a[r * n + k];
#pragma GCC unroll 16
            for (int j = 0; j < NR; j++) acc[r][j] += x * p[k * NR + j];
        }
    for (int r = 0; r < MR; r++)
        for (int j = 0; j < NR; j++) c[r * n + j] = acc[r][j];
#endif
}

typedef struct {
    const int32_t *a;
    int32_t *c;
    size_t n, row_begin, row_end;
} job;

static void *work(void *arg) {
    const job *w = arg;
    size_t n = w->n, panels = n / NR;
    for (size_t kb = 0; kb < n; kb += KC) {
        size_t kc = n - kb < KC ? n - kb : KC;
        for (size_t p = 0; p < panels; p++) {
            const int32_t *panel = packed + (p * n + kb) * NR;
            for (size_t i = w->row_begin; i < w->row_end; i += MR)
                micro(w->a + i * n + kb, panel, w->c + i * n + p * NR, n, kc);
        }
    }
    return NULL;
}

static void optimized(const int32_t *restrict a, const int32_t *restrict b, int32_t *restrict c, size_t n) {
    size_t panels = n / NR, full_cols = panels * NR, full_rows = n - n % MR, blocks = full_rows / MR;
    memset(c, 0, n * n * sizeof *c);
    for (size_t p = 0; p < panels; p++)
        for (size_t k = 0; k < n; k++)
            memcpy(packed + (p * n + k) * NR, b + k * n + p * NR, NR * sizeof *b);

    pthread_t ids[256];
    job jobs[256];
    int t_count = threads;
    for (int t = 0; t < t_count; t++) {
        jobs[t] = (job){a, c, n, blocks * t / t_count * MR, blocks * (t + 1) / t_count * MR};
        if (t + 1 < t_count) pthread_create(&ids[t], NULL, work, &jobs[t]);
    }
    work(&jobs[t_count - 1]);
    for (int t = 0; t + 1 < t_count; t++) pthread_join(ids[t], NULL);

    // Edges that don't fill a micro-kernel, if N isn't a multiple of 16 or of 4.
    for (size_t i = 0; i < n; i++)
        for (size_t j = i < full_rows ? full_cols : 0; j < n; j++) {
            int32_t sum = 0;
            for (size_t k = 0; k < n; k++) sum += a[i * n + k] * b[k * n + j];
            c[i * n + j] = sum;
        }
}

// ---- driver -------------------------------------------------------------------------------

static int compare(const void *x, const void *y) {
    double d = *(const double *)x - *(const double *)y;
    return (d > 0) - (d < 0);
}

int main(int argc, char **argv) {
    if (argc != 4) { fprintf(stderr, "usage: %s naive|reordered|optimized N REPS\n", argv[0]); return 2; }
    const char *variant = argv[1];
    size_t n = strtoul(argv[2], NULL, 10);
    int reps = atoi(argv[3]);
    void (*kernel)(const int32_t *, const int32_t *, int32_t *, size_t);
    if (strcmp(variant, "naive") == 0) kernel = naive;
    else if (strcmp(variant, "reordered") == 0) kernel = reordered;
    else if (strcmp(variant, "optimized") == 0) kernel = optimized;
    else { fprintf(stderr, "unknown variant %s\n", variant); return 2; }
    if (n < 1 || n > 2048 || reps < 1) { fprintf(stderr, "need 1 <= N <= 2048 and REPS >= 1\n"); return 2; }

    if (kernel == optimized) {
        long cores = sysconf(_SC_NPROCESSORS_ONLN);
        threads = getenv("THREADS") ? atoi(getenv("THREADS")) : (int)(cores > 0 ? cores : 1);
        if (threads < 1) threads = 1;
        if (threads > 256) threads = 256;
    }
    int32_t *a = malloc(n * n * sizeof *a), *b = malloc(n * n * sizeof *b), *c = malloc(n * n * sizeof *c);
    packed = malloc(n * n * sizeof *packed);
    double *times = malloc(reps * sizeof *times);
    if (!a || !b || !c || !packed || !times) { fprintf(stderr, "out of memory\n"); return 1; }
    for (size_t i = 0; i < n * n; i++) a[i] = next_value();
    for (size_t i = 0; i < n * n; i++) b[i] = next_value();

    // Warm-up: repeat for at least one second, so caches, clocks and any JIT are settled.
    for (double warm = now_ms();;) { kernel(a, b, c, n); if (now_ms() - warm >= 1000) break; }
    for (int r = 0; r < reps; r++) {
        double start = now_ms();
        kernel(a, b, c, n);
        times[r] = now_ms() - start;
    }
    int64_t checksum = 0;
    for (size_t i = 0; i < n * n; i++) checksum += c[i];
    qsort(times, reps, sizeof *times, compare);
    double median = reps % 2 ? times[reps / 2] : (times[reps / 2 - 1] + times[reps / 2]) / 2;
    printf("RESULT lang=%s variant=%s n=%zu reps=%d threads=%d min_ms=%.3f median_ms=%.3f checksum=%lld\n",
           getenv("LANG_LABEL") ? getenv("LANG_LABEL") : "c", variant, n, reps, threads, times[0], median,
           (long long)checksum);
    return 0;
}

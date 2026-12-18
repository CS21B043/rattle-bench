// Levenshtein distance benchmark in C. See ../SPEC.md.
//
//   naive      a full (m+1) x (n+1) table per pair
//   tworow     two rows per pair
//   optimized  Myers' bit-parallel algorithm in Hyyrö's block form, 64 cells per word,
//              and the pairs shared over THREADS threads (pthreads)
#define _DEFAULT_SOURCE
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static uint64_t seed = 42;

static uint32_t next_value(uint32_t k) {
    seed = (seed * 1103515245u + 12345u) % 2147483648u;
    return (uint32_t)((seed >> 16) % k);
}

static double now_ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}

static size_t count;
static uint8_t **strs;  // letters as codes 0..3
static size_t *lens;

static inline size_t min3(size_t a, size_t b, size_t c) {
    size_t m = a < b ? a : b;
    return m < c ? m : c;
}

static size_t naive(const uint8_t *a, size_t m, const uint8_t *b, size_t n) {
    size_t w = n + 1, *d = malloc((m + 1) * w * sizeof *d);
    for (size_t i = 0; i <= m; i++) d[i * w] = i;
    for (size_t j = 0; j <= n; j++) d[j] = j;
    for (size_t i = 1; i <= m; i++)
        for (size_t j = 1; j <= n; j++)
            d[i * w + j] = min3(d[(i - 1) * w + j] + 1, d[i * w + j - 1] + 1,
                                d[(i - 1) * w + j - 1] + (a[i - 1] != b[j - 1]));
    size_t r = d[m * w + n];
    free(d);
    return r;
}

static size_t tworow(const uint8_t *a, size_t m, const uint8_t *b, size_t n) {
    size_t *prev = malloc((n + 1) * sizeof *prev), *cur = malloc((n + 1) * sizeof *cur);
    for (size_t j = 0; j <= n; j++) prev[j] = j;
    for (size_t i = 1; i <= m; i++) {
        cur[0] = i;
        for (size_t j = 1; j <= n; j++)
            cur[j] = min3(prev[j] + 1, cur[j - 1] + 1, prev[j - 1] + (a[i - 1] != b[j - 1]));
        size_t *t = prev; prev = cur; cur = t;
    }
    size_t r = prev[n];
    free(prev);
    free(cur);
    return r;
}

// ---- optimized ----------------------------------------------------------------------------

#define MAX_WORDS 8  // 500 letters fit in 8 words of 64

static uint64_t (*peq)[MAX_WORDS][4];  // per string: for each word and letter, where it occurs

static void build_peq(size_t s) {
    memset(peq[s], 0, sizeof peq[s]);
    for (size_t i = 0; i < lens[s]; i++) peq[s][i / 64][strs[s][i]] |= 1ull << (i % 64);
}

// The distance from string `p` (the pattern, one bit per letter) to the letters b[0..n).
static size_t myers(size_t p, const uint8_t *restrict b, size_t n) {
    size_t m = lens[p], words = (m + 63) / 64, score = m;
    uint64_t last = 1ull << ((m - 1) % 64), vp[MAX_WORDS], vn[MAX_WORDS];
    const uint64_t (*eq)[4] = peq[p];
    for (size_t w = 0; w < words; w++) { vp[w] = ~0ull; vn[w] = 0; }
    for (size_t j = 0; j < n; j++) {
        uint64_t hp_carry = 1, hn_carry = 0;  // the top row of the table counts up by one
        uint8_t c = b[j];
        for (size_t w = 0; w < words; w++) {
            uint64_t x = eq[w][c] | hn_carry, v_p = vp[w], v_n = vn[w];
            uint64_t d0 = (((x & v_p) + v_p) ^ v_p) | x | v_n;
            uint64_t hp = v_n | ~(d0 | v_p), hn = d0 & v_p;
            uint64_t hp_in = hp_carry, hn_in = hn_carry;
            if (w + 1 < words) { hp_carry = hp >> 63; hn_carry = hn >> 63; }
            else { hp_carry = (hp & last) != 0; hn_carry = (hn & last) != 0; }
            hp = (hp << 1) | hp_in;
            hn = (hn << 1) | hn_in;
            vp[w] = hn | ~(d0 | hp);
            vn[w] = hp & d0;
        }
        score += hp_carry;
        score -= hn_carry;
    }
    return score;
}

static int threads = 1;
typedef struct { int t; uint64_t sum; } job;

static void *work(void *arg) {
    job *jb = arg;
    uint64_t sum = 0;
    for (size_t i = jb->t; i < count; i += threads)  // rows dealt round-robin, to balance the triangle
        for (size_t j = i + 1; j < count; j++) sum += myers(i, strs[j], lens[j]);
    jb->sum = sum;
    return NULL;
}

static uint64_t optimized(void) {
    for (size_t s = 0; s < count; s++) build_peq(s);
    pthread_t ids[256];
    job jobs[256];
    for (int t = 0; t < threads; t++) {
        jobs[t] = (job){t, 0};
        if (t + 1 < threads) pthread_create(&ids[t], NULL, work, &jobs[t]);
    }
    work(&jobs[threads - 1]);
    uint64_t sum = jobs[threads - 1].sum;
    for (int t = 0; t + 1 < threads; t++) {
        pthread_join(ids[t], NULL);
        sum += jobs[t].sum;
    }
    return sum;
}

static uint64_t all_pairs(size_t (*dist)(const uint8_t *, size_t, const uint8_t *, size_t)) {
    uint64_t sum = 0;
    for (size_t i = 0; i < count; i++)
        for (size_t j = i + 1; j < count; j++) sum += dist(strs[i], lens[i], strs[j], lens[j]);
    return sum;
}

static uint64_t run(const char *variant) {
    if (strcmp(variant, "naive") == 0) return all_pairs(naive);
    if (strcmp(variant, "tworow") == 0) return all_pairs(tworow);
    return optimized();
}

static int compare(const void *x, const void *y) {
    double d = *(const double *)x - *(const double *)y;
    return (d > 0) - (d < 0);
}

int main(int argc, char **argv) {
    if (argc != 4) { fprintf(stderr, "usage: %s naive|tworow|optimized N REPS\n", argv[0]); return 2; }
    const char *variant = argv[1];
    count = strtoul(argv[2], NULL, 10);
    int reps = atoi(argv[3]);
    if (strcmp(variant, "naive") && strcmp(variant, "tworow") && strcmp(variant, "optimized")) {
        fprintf(stderr, "unknown variant %s\n", variant);
        return 2;
    }
    if (count < 2 || count > 100000 || reps < 1) { fprintf(stderr, "need N >= 2 and REPS >= 1\n"); return 2; }
    if (strcmp(variant, "optimized") == 0) {
        long cores = sysconf(_SC_NPROCESSORS_ONLN);
        threads = getenv("THREADS") ? atoi(getenv("THREADS")) : (int)(cores > 0 ? cores : 1);
        if (threads < 1) threads = 1;
        if (threads > 256) threads = 256;
    }

    strs = malloc(count * sizeof *strs);
    lens = malloc(count * sizeof *lens);
    peq = malloc(count * sizeof *peq);
    double *times = malloc(reps * sizeof *times);
    if (!strs || !lens || !peq || !times) { fprintf(stderr, "out of memory\n"); return 1; }
    uint64_t cells = 0;
    for (size_t i = 0; i < count; i++) {
        lens[i] = 100 + next_value(401);
        strs[i] = malloc(lens[i]);
        for (size_t k = 0; k < lens[i]; k++) strs[i][k] = (uint8_t)next_value(4);
    }
    for (size_t i = 0; i < count; i++)
        for (size_t j = i + 1; j < count; j++) cells += (uint64_t)lens[i] * lens[j];

    // Warm-up: repeat for at least one second, so caches, clocks and any JIT are settled.
    uint64_t checksum = 0;
    for (double warm = now_ms();;) { checksum = run(variant); if (now_ms() - warm >= 1000) break; }
    for (int r = 0; r < reps; r++) {
        double start = now_ms();
        checksum = run(variant);
        times[r] = now_ms() - start;
    }
    qsort(times, reps, sizeof *times, compare);
    double median = reps % 2 ? times[reps / 2] : (times[reps / 2 - 1] + times[reps / 2]) / 2;
    printf("RESULT lang=%s variant=%s n=%zu reps=%d threads=%d work=%llu min_ms=%.3f median_ms=%.3f checksum=%llu\n",
           getenv("LANG_LABEL") ? getenv("LANG_LABEL") : "c", variant, count, reps, threads,
           (unsigned long long)cells, times[0], median, (unsigned long long)checksum);
    return 0;
}

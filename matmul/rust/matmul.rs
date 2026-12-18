// Matrix multiplication benchmark in Rust. See ../SPEC.md.
//
//   naive, reordered          ordinary indexing, which Rust bounds-checks at run time
//   naive-unchecked, ...      the same loops with `get_unchecked`: what a Rattle program gets
//                             for free once it proves that its indices are in bounds
//   optimized                 packed B panels, cache blocking, a 4x16 register-blocked micro-kernel
//                             (AVX2 intrinsics when the CPU has them, NEON on ARM), and one thread per core

use std::time::Instant;

fn next_value(seed: &mut u64) -> i32 {
    *seed = (*seed * 1103515245 + 12345) % 2147483648;
    ((*seed >> 16) % 1000) as i32
}

fn naive(a: &[i32], b: &[i32], c: &mut [i32], n: usize) {
    for i in 0..n {
        for j in 0..n {
            let mut sum = 0i32;
            for k in 0..n {
                sum += a[i * n + k] * b[k * n + j];
            }
            c[i * n + j] = sum;
        }
    }
}

fn reordered(a: &[i32], b: &[i32], c: &mut [i32], n: usize) {
    c.fill(0);
    for i in 0..n {
        for k in 0..n {
            let x = a[i * n + k];
            for j in 0..n {
                c[i * n + j] += x * b[k * n + j];
            }
        }
    }
}

fn naive_unchecked(a: &[i32], b: &[i32], c: &mut [i32], n: usize) {
    assert!(a.len() == n * n && b.len() == n * n && c.len() == n * n);
    for i in 0..n {
        for j in 0..n {
            let mut sum = 0i32;
            for k in 0..n {
                // SAFETY: i, j, k < n, so every index is below n * n, the length of each slice.
                sum += unsafe { a.get_unchecked(i * n + k) * b.get_unchecked(k * n + j) };
            }
            unsafe { *c.get_unchecked_mut(i * n + j) = sum };
        }
    }
}

fn reordered_unchecked(a: &[i32], b: &[i32], c: &mut [i32], n: usize) {
    assert!(a.len() == n * n && b.len() == n * n && c.len() == n * n);
    c.fill(0);
    for i in 0..n {
        for k in 0..n {
            // SAFETY: as above.
            let x = unsafe { *a.get_unchecked(i * n + k) };
            for j in 0..n {
                unsafe { *c.get_unchecked_mut(i * n + j) += x * b.get_unchecked(k * n + j) };
            }
        }
    }
}

// ---- optimized ----------------------------------------------------------------------------

const MR: usize = 4; // rows of C per micro-kernel
const NR: usize = 16; // columns of C per micro-kernel: two 8-lane AVX2 vectors
const KC: usize = 256; // depth of a block, so the slices of A and of a B panel stay in L1

/// C[0..4)[0..16) += A[0..4)[0..kc) * P[0..kc)[0..16), with row strides of n for A and C.
///
/// # Safety
/// `a` must be readable at `r * n + k`, `c` readable and writable at `r * n + j`, and `p`
/// readable at `k * NR + j`, for r < 4, k < kc and j < 16.
#[cfg(target_arch = "x86_64")]
#[target_feature(enable = "avx2")]
unsafe fn micro_avx2(a: *const i32, p: *const i32, c: *mut i32, n: usize, kc: usize) {
    use std::arch::x86_64::*;
    // Macros rather than closures, so that they compile with this function's AVX2 feature.
    macro_rules! ld {
        ($q:expr) => {
            _mm256_loadu_si256($q as *const __m256i)
        };
    }
    macro_rules! st {
        ($q:expr, $v:expr) => {
            _mm256_storeu_si256($q as *mut __m256i, $v)
        };
    }
    let (mut c00, mut c01) = (ld!(c), ld!(c.add(8)));
    let (mut c10, mut c11) = (ld!(c.add(n)), ld!(c.add(n + 8)));
    let (mut c20, mut c21) = (ld!(c.add(2 * n)), ld!(c.add(2 * n + 8)));
    let (mut c30, mut c31) = (ld!(c.add(3 * n)), ld!(c.add(3 * n + 8)));
    for k in 0..kc {
        let b0 = ld!(p.add(k * NR));
        let b1 = ld!(p.add(k * NR + 8));
        let x = _mm256_set1_epi32(*a.add(k));
        c00 = _mm256_add_epi32(c00, _mm256_mullo_epi32(x, b0));
        c01 = _mm256_add_epi32(c01, _mm256_mullo_epi32(x, b1));
        let x = _mm256_set1_epi32(*a.add(n + k));
        c10 = _mm256_add_epi32(c10, _mm256_mullo_epi32(x, b0));
        c11 = _mm256_add_epi32(c11, _mm256_mullo_epi32(x, b1));
        let x = _mm256_set1_epi32(*a.add(2 * n + k));
        c20 = _mm256_add_epi32(c20, _mm256_mullo_epi32(x, b0));
        c21 = _mm256_add_epi32(c21, _mm256_mullo_epi32(x, b1));
        let x = _mm256_set1_epi32(*a.add(3 * n + k));
        c30 = _mm256_add_epi32(c30, _mm256_mullo_epi32(x, b0));
        c31 = _mm256_add_epi32(c31, _mm256_mullo_epi32(x, b1));
    }
    st!(c, c00);
    st!(c.add(8), c01);
    st!(c.add(n), c10);
    st!(c.add(n + 8), c11);
    st!(c.add(2 * n), c20);
    st!(c.add(2 * n + 8), c21);
    st!(c.add(3 * n), c30);
    st!(c.add(3 * n + 8), c31);
}

/// The same with NEON, which every 64-bit ARM processor has: 16 accumulators of 4 lanes.
///
/// # Safety
/// As for `micro_avx2`.
#[cfg(target_arch = "aarch64")]
#[inline(always)]
unsafe fn micro_neon(a: *const i32, p: *const i32, c: *mut i32, n: usize, kc: usize) {
    use std::arch::aarch64::*;
    let mut acc = [[vdupq_n_s32(0); 4]; MR];
    for r in 0..MR {
        for q in 0..4 {
            acc[r][q] = vld1q_s32(c.add(r * n + 4 * q));
        }
    }
    for k in 0..kc {
        let b = [
            vld1q_s32(p.add(k * NR)),
            vld1q_s32(p.add(k * NR + 4)),
            vld1q_s32(p.add(k * NR + 8)),
            vld1q_s32(p.add(k * NR + 12)),
        ];
        for r in 0..MR {
            let x = *a.add(r * n + k);
            for q in 0..4 {
                acc[r][q] = vmlaq_n_s32(acc[r][q], b[q], x);
            }
        }
    }
    for r in 0..MR {
        for q in 0..4 {
            vst1q_s32(c.add(r * n + 4 * q), acc[r][q]);
        }
    }
}

/// The same, in fixed-size loops that the compiler vectorizes for any target.
///
/// # Safety
/// As for `micro_avx2`.
#[cfg(not(target_arch = "aarch64"))]
#[inline(always)]
unsafe fn micro_generic(a: *const i32, p: *const i32, c: *mut i32, n: usize, kc: usize) {
    let mut acc = [[0i32; NR]; MR];
    for r in 0..MR {
        for j in 0..NR {
            acc[r][j] = *c.add(r * n + j);
        }
    }
    for k in 0..kc {
        let row = &*(p.add(k * NR) as *const [i32; NR]);
        for r in 0..MR {
            let x = *a.add(r * n + k);
            for j in 0..NR {
                acc[r][j] += x * row[j];
            }
        }
    }
    for r in 0..MR {
        for j in 0..NR {
            *c.add(r * n + j) = acc[r][j];
        }
    }
}

#[derive(Clone, Copy)]
struct Ptr(*mut i32);
unsafe impl Send for Ptr {}
unsafe impl Sync for Ptr {}

fn optimized(a: &[i32], b: &[i32], c: &mut [i32], n: usize, packed: &mut [i32], threads: usize) {
    assert!(a.len() == n * n && b.len() == n * n && c.len() == n * n && packed.len() == n * n);
    let panels = n / NR;
    let full_cols = panels * NR;
    let full_rows = n - n % MR;
    let blocks = full_rows / MR;
    c.fill(0);
    for p in 0..panels {
        for k in 0..n {
            packed[(p * n + k) * NR..][..NR].copy_from_slice(&b[k * n + p * NR..][..NR]);
        }
    }
    #[cfg(target_arch = "x86_64")]
    let avx2 = is_x86_feature_detected!("avx2");
    #[cfg(not(target_arch = "x86_64"))]
    let avx2 = false;

    let packed: &[i32] = packed;
    let cp = Ptr(c.as_mut_ptr());
    std::thread::scope(|s| {
        for t in 0..threads {
            let (begin, end) = (blocks * t / threads * MR, blocks * (t + 1) / threads * MR);
            let work = move || {
                let cp = cp;
                for kb in (0..n).step_by(KC) {
                    let kc = KC.min(n - kb);
                    for p in 0..panels {
                        let panel = packed[(p * n + kb) * NR..].as_ptr();
                        for i in (begin..end).step_by(MR) {
                            // SAFETY: rows i..i+4 < full_rows <= n, columns p*16..p*16+16 <= n and
                            // k < n, so every access is inside its slice. Each thread writes only its
                            // own rows begin..end of C, so the threads never write the same element.
                            unsafe {
                                let ap = a.as_ptr().add(i * n + kb);
                                let cq = cp.0.add(i * n + p * NR);
                                #[cfg(target_arch = "x86_64")]
                                if avx2 {
                                    micro_avx2(ap, panel, cq, n, kc);
                                    continue;
                                }
                                let _ = avx2;
                                #[cfg(target_arch = "aarch64")]
                                micro_neon(ap, panel, cq, n, kc);
                                #[cfg(not(target_arch = "aarch64"))]
                                micro_generic(ap, panel, cq, n, kc);
                            }
                        }
                    }
                }
            };
            if t + 1 < threads {
                s.spawn(work);
            } else {
                work();
            }
        }
    });

    // Edges that don't fill a micro-kernel, if N isn't a multiple of 16 or of 4.
    for i in 0..n {
        for j in (if i < full_rows { full_cols } else { 0 })..n {
            let mut sum = 0i32;
            for k in 0..n {
                sum += a[i * n + k] * b[k * n + j];
            }
            c[i * n + j] = sum;
        }
    }
}

// ---- driver -------------------------------------------------------------------------------

fn main() {
    let args: Vec<String> = std::env::args().collect();
    if args.len() != 4 {
        eprintln!("usage: {} VARIANT N REPS", args[0]);
        std::process::exit(2);
    }
    let variant = args[1].as_str();
    let n: usize = args[2].parse().expect("N");
    let reps: usize = args[3].parse().expect("REPS");
    assert!((1..=2048).contains(&n) && reps >= 1, "need 1 <= N <= 2048 and REPS >= 1");
    let threads = if variant == "optimized" {
        std::env::var("THREADS")
            .ok()
            .and_then(|t| t.parse().ok())
            .unwrap_or_else(|| std::thread::available_parallelism().map_or(1, |p| p.get()))
            .clamp(1, 256)
    } else {
        1
    };
    if !matches!(variant, "naive" | "reordered" | "naive-unchecked" | "reordered-unchecked" | "optimized") {
        eprintln!("unknown variant {variant}");
        std::process::exit(2);
    }

    let mut seed = 42u64;
    let a: Vec<i32> = (0..n * n).map(|_| next_value(&mut seed)).collect();
    let b: Vec<i32> = (0..n * n).map(|_| next_value(&mut seed)).collect();
    let mut c = vec![0i32; n * n];
    let mut packed = vec![0i32; n * n];
    let mut run = |c: &mut [i32]| match variant {
        "naive" => naive(&a, &b, c, n),
        "reordered" => reordered(&a, &b, c, n),
        "naive-unchecked" => naive_unchecked(&a, &b, c, n),
        "reordered-unchecked" => reordered_unchecked(&a, &b, c, n),
        _ => optimized(&a, &b, c, n, &mut packed, threads),
    };

    // Warm-up: repeat for at least one second, so caches, clocks and any JIT are settled.
    let warm = Instant::now();
    run(&mut c);
    while warm.elapsed().as_secs_f64() < 1.0 {
        run(&mut c);
    }
    let mut times = Vec::with_capacity(reps);
    for _ in 0..reps {
        let start = Instant::now();
        run(&mut c);
        times.push(start.elapsed().as_secs_f64() * 1e3);
    }
    let checksum: i64 = c.iter().map(|&x| x as i64).sum();
    times.sort_by(|x, y| x.partial_cmp(y).unwrap());
    let median = if reps % 2 == 1 { times[reps / 2] } else { (times[reps / 2 - 1] + times[reps / 2]) / 2.0 };
    let label = std::env::var("LANG_LABEL").unwrap_or_else(|_| "rust".into());
    println!(
        "RESULT lang={label} variant={variant} n={n} reps={reps} threads={threads} min_ms={:.3} median_ms={median:.3} checksum={checksum}",
        times[0]
    );
}

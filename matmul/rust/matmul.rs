// Matrix multiplication benchmark in Rust. See ../SPEC.md.
//
// `naive` and `reordered` use ordinary indexing, which Rust bounds-checks at run time.
// `naive-unchecked` and `reordered-unchecked` use `get_unchecked`, which is what a Rattle
// program gets for free once it proves its indices are in bounds.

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
    let kernel: fn(&[i32], &[i32], &mut [i32], usize) = match variant {
        "naive" => naive,
        "reordered" => reordered,
        "naive-unchecked" => naive_unchecked,
        "reordered-unchecked" => reordered_unchecked,
        _ => {
            eprintln!("unknown variant {variant}");
            std::process::exit(2);
        }
    };

    let mut seed = 42u64;
    let a: Vec<i32> = (0..n * n).map(|_| next_value(&mut seed)).collect();
    let b: Vec<i32> = (0..n * n).map(|_| next_value(&mut seed)).collect();
    let mut c = vec![0i32; n * n];

    kernel(&a, &b, &mut c, n); // warm-up
    let mut times = Vec::with_capacity(reps);
    for _ in 0..reps {
        let start = Instant::now();
        kernel(&a, &b, &mut c, n);
        times.push(start.elapsed().as_secs_f64() * 1e3);
    }
    let checksum: i64 = c.iter().map(|&x| x as i64).sum();
    times.sort_by(|x, y| x.partial_cmp(y).unwrap());
    let median = if reps % 2 == 1 { times[reps / 2] } else { (times[reps / 2 - 1] + times[reps / 2]) / 2.0 };
    let label = std::env::var("LANG_LABEL").unwrap_or_else(|_| "rust".into());
    println!(
        "RESULT lang={label} variant={variant} n={n} reps={reps} min_ms={:.3} median_ms={median:.3} checksum={checksum}",
        times[0]
    );
}

// Levenshtein distance benchmark in Rust. See ../SPEC.md.
//
//   naive      a full (m+1) x (n+1) table per pair
//   tworow     two rows per pair
//   optimized  Myers' bit-parallel algorithm in Hyyrö's block form, 64 cells per word,
//              and the pairs shared over THREADS threads

use std::time::Instant;

fn next_value(seed: &mut u64, k: u64) -> u64 {
    *seed = (*seed * 1103515245 + 12345) % 2147483648;
    (*seed >> 16) % k
}

fn naive(a: &[u8], b: &[u8]) -> usize {
    let (m, n) = (a.len(), b.len());
    let w = n + 1;
    let mut d = vec![0usize; (m + 1) * w];
    for i in 0..=m {
        d[i * w] = i;
    }
    for j in 0..=n {
        d[j] = j;
    }
    for i in 1..=m {
        for j in 1..=n {
            let cost = (a[i - 1] != b[j - 1]) as usize;
            d[i * w + j] = (d[(i - 1) * w + j] + 1).min(d[i * w + j - 1] + 1).min(d[(i - 1) * w + j - 1] + cost);
        }
    }
    d[m * w + n]
}

fn tworow(a: &[u8], b: &[u8]) -> usize {
    let n = b.len();
    let mut prev: Vec<usize> = (0..=n).collect();
    let mut cur = vec![0usize; n + 1];
    for (i, &x) in a.iter().enumerate() {
        cur[0] = i + 1;
        for j in 1..=n {
            let cost = (x != b[j - 1]) as usize;
            cur[j] = (prev[j] + 1).min(cur[j - 1] + 1).min(prev[j - 1] + cost);
        }
        std::mem::swap(&mut prev, &mut cur);
    }
    prev[n]
}

// ---- optimized ----------------------------------------------------------------------------

const MAX_WORDS: usize = 8; // 500 letters fit in 8 words of 64

type Peq = [[u64; 4]; MAX_WORDS];

fn build_peq(s: &[u8]) -> Peq {
    let mut peq = [[0u64; 4]; MAX_WORDS];
    for (i, &c) in s.iter().enumerate() {
        peq[i / 64][c as usize] |= 1 << (i % 64);
    }
    peq
}

/// The distance from the pattern (of length m, as its bit masks) to the letters of b.
fn myers(eq: &Peq, m: usize, b: &[u8]) -> usize {
    let words = m.div_ceil(64);
    let last = 1u64 << ((m - 1) % 64);
    let mut vp = [!0u64; MAX_WORDS];
    let mut vn = [0u64; MAX_WORDS];
    let mut score = m;
    for &c in b {
        let (mut hp_carry, mut hn_carry) = (1u64, 0u64); // the top row counts up by one
        for w in 0..words {
            let x = eq[w][c as usize] | hn_carry;
            let (v_p, v_n) = (vp[w], vn[w]);
            let d0 = ((x & v_p).wrapping_add(v_p) ^ v_p) | x | v_n;
            let mut hp = v_n | !(d0 | v_p);
            let mut hn = d0 & v_p;
            let (hp_in, hn_in) = (hp_carry, hn_carry);
            if w + 1 < words {
                hp_carry = hp >> 63;
                hn_carry = hn >> 63;
            } else {
                hp_carry = ((hp & last) != 0) as u64;
                hn_carry = ((hn & last) != 0) as u64;
            }
            hp = (hp << 1) | hp_in;
            hn = (hn << 1) | hn_in;
            vp[w] = hn | !(d0 | hp);
            vn[w] = hp & d0;
        }
        score = score + hp_carry as usize - hn_carry as usize;
    }
    score
}

fn optimized(strs: &[Vec<u8>], threads: usize) -> u64 {
    let peqs: Vec<Peq> = strs.iter().map(|s| build_peq(s)).collect();
    let count = strs.len();
    let work = |t: usize| -> u64 {
        let mut sum = 0u64;
        // Rows dealt round-robin, to balance the triangle of pairs.
        for i in (t..count).step_by(threads) {
            for j in i + 1..count {
                sum += myers(&peqs[i], strs[i].len(), &strs[j]) as u64;
            }
        }
        sum
    };
    if threads == 1 {
        return work(0);
    }
    std::thread::scope(|s| {
        let handles: Vec<_> = (1..threads).map(|t| s.spawn(move || work(t))).collect();
        let mine = work(0);
        mine + handles.into_iter().map(|h| h.join().unwrap()).sum::<u64>()
    })
}

fn all_pairs(strs: &[Vec<u8>], dist: fn(&[u8], &[u8]) -> usize) -> u64 {
    let mut sum = 0u64;
    for i in 0..strs.len() {
        for j in i + 1..strs.len() {
            sum += dist(&strs[i], &strs[j]) as u64;
        }
    }
    sum
}

fn main() {
    let args: Vec<String> = std::env::args().collect();
    if args.len() != 4 {
        eprintln!("usage: {} naive|tworow|optimized N REPS", args[0]);
        std::process::exit(2);
    }
    let variant = args[1].as_str();
    let count: usize = args[2].parse().expect("N");
    let reps: usize = args[3].parse().expect("REPS");
    assert!(count >= 2 && reps >= 1, "need N >= 2 and REPS >= 1");
    if !matches!(variant, "naive" | "tworow" | "optimized") {
        eprintln!("unknown variant {variant}");
        std::process::exit(2);
    }
    let threads = if variant == "optimized" {
        std::env::var("THREADS")
            .ok()
            .and_then(|t| t.parse().ok())
            .unwrap_or_else(|| std::thread::available_parallelism().map_or(1, |p| p.get()))
            .clamp(1, 256)
    } else {
        1
    };

    let mut seed = 42u64;
    let mut strs: Vec<Vec<u8>> = Vec::with_capacity(count);
    for _ in 0..count {
        let len = 100 + next_value(&mut seed, 401) as usize;
        strs.push((0..len).map(|_| next_value(&mut seed, 4) as u8).collect());
    }
    let mut cells = 0u64;
    for i in 0..count {
        for j in i + 1..count {
            cells += (strs[i].len() * strs[j].len()) as u64;
        }
    }
    let run = || match variant {
        "naive" => all_pairs(&strs, naive),
        "tworow" => all_pairs(&strs, tworow),
        _ => optimized(&strs, threads),
    };

    // Warm-up: repeat for at least one second, so caches, clocks and any JIT are settled.
    let warm = Instant::now();
    let mut checksum = run();
    while warm.elapsed().as_secs_f64() < 1.0 {
        checksum = run();
    }
    let mut times = Vec::with_capacity(reps);
    for _ in 0..reps {
        let start = Instant::now();
        checksum = run();
        times.push(start.elapsed().as_secs_f64() * 1e3);
    }
    times.sort_by(|x, y| x.partial_cmp(y).unwrap());
    let median = if reps % 2 == 1 { times[reps / 2] } else { (times[reps / 2 - 1] + times[reps / 2]) / 2.0 };
    let label = std::env::var("LANG_LABEL").unwrap_or_else(|_| "rust".into());
    println!(
        "RESULT lang={label} variant={variant} n={count} reps={reps} threads={threads} work={cells} min_ms={:.3} median_ms={median:.3} checksum={checksum}",
        times[0]
    );
}

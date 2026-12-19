# Experiment: the reordered loop over `&Vec` and over slices

Does Rattle's reordered matrix multiplication run slower when it takes `&Vec<i32>` than when it takes slices? [`main.rt`](main.rt) is the benchmark program with two more variants, `reordered-slices` and `reordered-slices-wrapping`: the same loops with `&[i32]` and `&mut [i32]` parameters, called from the same function, so all four loops are in one executable. The benchmark program itself is unchanged.

[Run 50479701229](https://github.com/CS21B043/rattle-bench/actions/runs/50479701229) of **Experiment vec vs slice**: an AMD EPYC 9V74 runner, Rattle `3237c1496` (proved, `-O3`), rustc 1.100.1, one pinned core (`taskset -c 1`). Each cell is the median of the best time in each of three processes. Every program printed the same checksum at every size.

| ms | 256×256 | 512×512 | 1024×1024 |
|---|--:|--:|--:|
| Rattle, `&Vec`, overflow checks | 16.93 | 136.6 | 1,076 |
| Rattle, slices, overflow checks | 8.16 | 64.4 | 512 |
| Rattle, `&Vec`, wrapping | 1.59 | 11.0 | 75.8 |
| Rattle, slices, wrapping | 0.71 | 6.5 | 53.2 |
| Rust (default), slices | 2.58 | 19.8 | 156 |
| Rust, `-C overflow-checks=on`, slices | 13.43 | 106.3 | 844 |

The unchanged benchmark program gave the same times as the `&Vec` variants here (16.90 and 1.58 ms at 256), so adding the slice variants didn't change how the `&Vec` loops were compiled.

## The machine code

From the run's artifact, which has the executables, their disassembly and a profile of each loop.

With overflow checks over `&Vec`, each element takes 23 instructions. The loop reloads each vector's data pointer and length from memory, checks both indices against those lengths, checks the index arithmetic for overflow, and checks the multiply and the add:

```
9116:  mov    rax,r12
9119:  add    rax,r10
911c:  jb     <panic>                    ; index arithmetic overflowed
9122:  cmp    rax,QWORD PTR [rbx+0x10]   ; b.len, from memory
9126:  jae    <panic>
912c:  mov    rsi,QWORD PTR [rbx]        ; b.ptr, from memory
912f:  mov    esi,DWORD PTR [rsi+rax*4]
9132:  imul   esi,ebp
9135:  jo     <panic>
913b:  mov    rax,r10
913e:  not    rax
9141:  cmp    r11,rax
9144:  ja     <panic>                    ; index arithmetic overflowed
914a:  lea    rax,[r11+r10*1]
914e:  cmp    rax,QWORD PTR [r8+0x10]    ; c.len, from memory
9152:  jae    <panic>
9158:  mov    rdi,QWORD PTR [r8]         ; c.ptr, from memory
915b:  add    esi,DWORD PTR [rdi+rax*4]
915e:  jo     <panic>
9164:  inc    r10
9167:  mov    DWORD PTR [rdi+rax*4],esi
916a:  cmp    r10,rdx
916d:  jb     9116
```

Over slices, the index checks run once before the inner loop, the pointers stay in registers, and each element takes 9 instructions. Only the overflow checks on the multiply and the add remain, so the loop is still scalar:

```
95b1:  cmp    rcx,rdx                    ; the bounds, checked once
95b4:  jb     <panic>
95b6:  cmp    r10,r13
95b9:  ja     <panic>
       ...
95c5:  mov    ecx,DWORD PTR [r8+rax*4]
95c9:  imul   ecx,r11d
95cd:  jo     <panic>
95d3:  add    ecx,DWORD PTR [rsi+rax*4]
95d6:  jo     <panic>
95dc:  mov    DWORD PTR [rsi+rax*4],ecx
95df:  inc    rax
95e2:  cmp    rax,rdx
95e5:  jb     95c5
```

With wrapping arithmetic, both versions compile the inner loop to the same AVX2 code (`vpmulld` and `vpaddd` on `ymm` registers, unrolled four times). The slice version is still faster, by 2.2× at 256 and 1.4× at 1024: the gap shrinks as the rows get longer, so it is in the code that runs before and after each row, which differs between the two. This experiment doesn't show why.

## What this shows and doesn't

- On this machine, the same checked loop runs 2.1× faster over slices than over `&Vec`, because the compiler then hoists the index checks and keeps the pointers in registers.
- It is one CPU type and one compiler commit. The benchmark's own results are from an Intel runner and are not changed by this.
- It doesn't explain the difference between the wrapping versions.

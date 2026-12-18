import random
import time

#Matrices: Integers from 0 to RAND_MAX of C which is 0x7fff(atleast in my machine/env)

N = 1024
avg_matmul_time = 0
best_of = 1

for _ in range(best_of):
    A =  [[random.randint(0, 0x7fff) for _ in range(N)] for _ in range(N)]
    # print(len(A), len(A[0]))

    B =  [[random.randint(0, 0x7fff) for _ in range(N)] for _ in range(N)]

    C =  [[0 for _ in range(N)] for _ in range(N)]

    start = time.time()
    for i in range(N):
        for j in range(N):
            for k in range(N):
                C[i][j]+=A[i][k] * B[k][j]
    end = time.time()
    print(f"Time spent for naive MatMul in Python for {N}*{N} matrices is: {end-start:.6f} seconds")
    avg_matmul_time += end-start
 
print(f"Average time for naive MatMul in Python for {N}*{N} matrices \
      after {best_of} tries is: {avg_matmul_time/best_of:.6f} seconds")
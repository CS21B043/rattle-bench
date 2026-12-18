import numpy as np
import time

# Matrices: Integers from 0 to RAND_MAX of C which is 0x7fff (at least in my machine/env)
N = 256
avg_matmul_time = 0
best_of = 10

for _ in range(best_of):
    # Generate random matrices using NumPy with values from 0 to 0x7fff
    A = np.random.randint(0, 0x8000, size=(N, N), dtype=np.int32)
    B = np.random.randint(0, 0x8000, size=(N, N), dtype=np.int32)
    
    C = np.zeros((N, N), dtype=np.int32)

    # Start the timer
    start = time.time()
    
    # Matrix multiplication using NumPy
    C = np.dot(A, B)
    
    # End the timer
    end = time.time()
    
    print(f"Time spent for MatMul in Python with NumPy for {N}*{N} matrices is: {end-start:.6f} seconds")
    
    avg_matmul_time += end - start

print(f"Average time for MatMul in Python with NumPy for {N}*{N} matrices \
      after {best_of} tries is: {avg_matmul_time / best_of:.6f} seconds")

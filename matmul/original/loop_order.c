//Try out on O0, O1, O2, O3, Ofast: Ofast is the "most optimal" for speed/performance
//I had to switch to dynamic memory because I couldn't declare 3 512*512 arrays(Stack Overflow)
//ChatGPT said typical Stack Size~1MB per prog, 512*512*4 was exactly 1MB, so couldnt declare 3 of them.

#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define N 2048
#define best_of 1

void gen_matrix(int **A){
    for(int i=0;i<N;i++){
        for(int j=0;j<N;j++){
            A[i][j] = rand();
        }
    }
}

void reset_matrix(int **C){
    for(int i=0;i<N;i++){
        for(int j=0;j<N;j++){
            C[i][j] = 0;
        }
    }
}

int main(){
    srand(time(0));
    int **A = (int **)malloc(N * sizeof(int *));
    int **B = (int **)malloc(N * sizeof(int *));
    int **C = (int **)malloc(N * sizeof(int *));
    for (int i = 0; i < N; i++) {
        A[i] = (int *)malloc(N * sizeof(int));
        B[i] = (int *)malloc(N * sizeof(int));
        C[i] = (int *)malloc(N * sizeof(int));
    }
    double avg_matmul_time = 0, diff;
    clock_t start, end;
    for(int a=0;a<best_of;a++){
        gen_matrix(A);
        gen_matrix(B);
        reset_matrix(C);
        start = clock();
        for(int i=0;i<N;i++){
            for(int k=0;k<N;k++){
                for(int j=0;j<N;j++){
                    C[i][j]+=A[i][k]*B[k][j];
                }
            }
        }
        end = clock();
        diff = ((double)end-(double)start)/CLOCKS_PER_SEC;
        avg_matmul_time += diff;
        printf("Time spent for good loop-reordered MatMul in C for %d*%d matrices is: %6lf seconds\n", N,N, diff);
    }
    printf("Average time for good loop-reordered MatMul \
    in C after %d tries for %d*%d matrices is: %6lf seconds\n", best_of,N,N, avg_matmul_time/best_of);
    return 0;
}

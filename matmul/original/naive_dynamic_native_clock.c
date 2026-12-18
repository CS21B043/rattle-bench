#include <windows.h>
#include <stdio.h>
#include <stdlib.h>


#define N 512
#define best_of 10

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
    int **A = (int **)malloc(N * sizeof(int *));
    int **B = (int **)malloc(N * sizeof(int *));
    int **C = (int **)malloc(N * sizeof(int *));
    for (int i = 0; i < N; i++) {
        A[i] = (int *)malloc(N * sizeof(int));
        B[i] = (int *)malloc(N * sizeof(int));
        C[i] = (int *)malloc(N * sizeof(int));
    }
    double avg_matmul_time = 0, diff;
    LARGE_INTEGER frequency, start, end;
    // Get the frequency of the high-resolution timer
    QueryPerformanceFrequency(&frequency);
    for(int a=0;a<best_of;a++){
        gen_matrix(A);
        gen_matrix(B);
        reset_matrix(C);
        // Start time
        QueryPerformanceCounter(&start);
        for(int i=0;i<N;i++){
            for(int j=0;j<N;j++){
                for(int k=0;k<N;k++){
                    // *(*(C+i) +j)+= *(*(A+i) + k) * (*(*(B+k)+ j));
                    C[i][j]+=A[i][k]*B[k][j];
                }
            }
        }
        QueryPerformanceCounter(&end);
        diff = (double)(end.QuadPart - start.QuadPart) / frequency.QuadPart;
        avg_matmul_time += diff;
        printf("High Accuracy Time spent for naive MatMul in C for %d*%d matrices is: %6lf seconds\n", N,N, diff);
    }
    printf("Average High Accuracy time for naive MatMul \
    in C after %d tries for %d*%d matrices is: %6lf seconds\n", best_of,N,N, avg_matmul_time/best_of);
    return 0;
}

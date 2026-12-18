#include <windows.h>
#include <stdio.h>
#include <stdlib.h>


#define N 256
#define best_of 10

void gen_matrix(int A[][N]){
    for(int i=0;i<N;i++){
        for(int j=0;j<N;j++){
            A[i][j] = rand();
        }
    }
}

void reset_matrix(int C[][N]){
    for(int i=0;i<N;i++){
        for(int j=0;j<N;j++){
            C[i][j] = 0;
        }
    }
}

int main(){
    int A[N][N];
    int B[N][N];
    int C[N][N];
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

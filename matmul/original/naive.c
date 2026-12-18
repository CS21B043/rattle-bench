//Try out on O0, O1, O2, O3, Ofast: Ofast is the "most optimal" for speed/performance


#include <stdio.h>
#include <stdlib.h>
#include <time.h>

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
    srand(time(0));
    int A[N][N];
    int B[N][N];
    int C[N][N];
    double avg_matmul_time = 0, diff;
    clock_t start, end;
    for(int a=0;a<best_of;a++){
        gen_matrix(A);
        gen_matrix(B);
        reset_matrix(C);
        start = clock();
        for(int i=0;i<N;i++){
            for(int j=0;j<N;j++){
                for(int k=0;k<N;k++){
                    C[i][j]+=A[i][k]*B[k][j];
                }
            }
        }
        end = clock();
        diff = ((double)end-(double)start)/CLOCKS_PER_SEC;
        avg_matmul_time += diff;
        printf("Time spent for naive MatMul in C for %d*%d matrices is: %6lf seconds\n", N,N, diff);
    }
    printf("Average time for naive MatMul \
    in C after %d tries for %d*%d matrices is: %6lf seconds\n", best_of,N,N, avg_matmul_time/best_of);
    return 0;
}

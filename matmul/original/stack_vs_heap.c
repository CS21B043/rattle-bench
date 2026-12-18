#include <windows.h>
#include <stdio.h>
#include <stdlib.h>


#define N 256
#define best_of 10


int main(){
    int **A = (int **)malloc(N * sizeof(int *));
    // int **B = (int **)malloc(N * sizeof(int *));
    // int **C = (int **)malloc(N * sizeof(int *));
    for (int i = 0; i < N; i++) {
        A[i] = (int *)malloc(N * sizeof(int));
        // B[i] = (int *)malloc(N * sizeof(int));
        // C[i] = (int *)malloc(N * sizeof(int));
    }
    int B[N][N];
    double avg_stack_time = 0, avg_heap_time=0, diff;
    LARGE_INTEGER frequency, start, end;
    // Get the frequency of the high-resolution timer
    QueryPerformanceFrequency(&frequency);
    for(int a=0;a<best_of;a++){
        // Start time
        QueryPerformanceCounter(&start);
        for(int k = 0;k<N;k++){
            for(int i=0;i<N;i++){
                for(int j=0;j<N;j++){
                    A[i][j]=1;
                }
            }
        }
        QueryPerformanceCounter(&end);
        diff = (double)(end.QuadPart - start.QuadPart) / frequency.QuadPart;
        avg_heap_time += diff;
        printf("High Accuracy Time spent for heap access in C for %d*%d matrices is: %6lf seconds\n", N,N, diff);
        QueryPerformanceCounter(&start);
        for(int k=0;k<N;k++){
            for(int i=0;i<N;i++){
                for(int j=0;j<N;j++){
                    B[i][j]=1;
                }
            }
        }
        QueryPerformanceCounter(&end);
        diff = (double)(end.QuadPart - start.QuadPart) / frequency.QuadPart;
        avg_stack_time += diff;
        printf("High Accuracy Time spent for stack access in C for %d*%d matrices is: %6lf seconds\n", N,N, diff);
    }
    printf("Average High Accuracy time for heap access \
    in C after %d tries for %d*%d matrices is: %6lf seconds\n", best_of,N,N, avg_heap_time/best_of);
    printf("Average High Accuracy time for stack access \
    in C after %d tries for %d*%d matrices is: %6lf seconds\n", best_of,N,N, avg_stack_time/best_of);
    return 0;
}

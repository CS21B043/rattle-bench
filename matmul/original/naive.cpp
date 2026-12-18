#include <iostream>
#include <vector>
#include <cstdlib>
#include <ctime>
#include <chrono>

#define N 256
#define best_of 10

using namespace std;
using namespace chrono;

// Function to generate a matrix with random values
void gen_matrix(vector<vector<int>>& A) {
    for (int i = 0; i < N; i++) {
        for (int j = 0; j < N; j++) {
            A[i][j] = rand();
        }
    }
}

// Function to reset a matrix to all zeroes
void reset_matrix(vector<vector<int>>& C) {
    for (int i = 0; i < N; i++) {
        fill(C[i].begin(), C[i].end(), 0);
    }
}

int main() {
    srand(time(0));

    // Initialize matrices
    vector<vector<int>> A(N, vector<int>(N));
    vector<vector<int>> B(N, vector<int>(N));
    vector<vector<int>> C(N, vector<int>(N));

    double avg_matmul_time = 0.0;

    for (int a = 0; a < best_of; a++) {
        // Generate random matrices
        gen_matrix(A);
        gen_matrix(B);

        // Reset matrix C to zero
        reset_matrix(C);

        // Measure matrix multiplication time
        auto start = high_resolution_clock::now();

        for (int i = 0; i < N; i++) {
            for (int j = 0; j < N; j++) {
                for (int k = 0; k < N; k++) {
                    C[i][j] += A[i][k] * B[k][j];
                }
            }
        }

        auto end = high_resolution_clock::now();

        // Calculate the elapsed time in seconds
        double diff = duration_cast<duration<double>>(end - start).count();
        avg_matmul_time += diff;

        cout << "Time spent for naive MatMul in C++ for " << N << "*" << N 
             << " matrices is: " << diff << " seconds" << endl;
    }

    cout << "Average time for naive MatMul in C++ after " << best_of 
         << " tries for " << N << "*" << N << " matrices is: " 
         << avg_matmul_time / best_of << " seconds" << endl;

    return 0;
}

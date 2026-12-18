import java.util.Random;

public class naive {
    static final int N = 256; // Matrix size
    static final int best_of = 10; // Number of iterations for averaging

    // Generate a matrix with random values
    public static void genMatrix(int[][] matrix, Random rand) {
        for (int i = 0; i < N; i++) {
            for (int j = 0; j < N; j++) {
                matrix[i][j] = rand.nextInt(0x7fff); // Generate random integers
            }
        }
    }

    // Reset a matrix to all zeroes
    public static void resetMatrix(int[][] matrix) {
        for (int i = 0; i < N; i++) {
            for (int j = 0; j < N; j++) {
                matrix[i][j] = 0;
            }
        }
    }

    public static void main(String[] args) {
        Random rand = new Random();

        // Initialize matrices
        int[][] A = new int[N][N];
        int[][] B = new int[N][N];
        int[][] C = new int[N][N];

        double avgMatmulTime = 0.0;

        for (int a = 0; a < best_of; a++) {
            // Generate random matrices
            genMatrix(A, rand);
            genMatrix(B, rand);

            // Reset matrix C to zero
            resetMatrix(C);

            // Measure matrix multiplication time
            long start = System.nanoTime();

            for (int i = 0; i < N; i++) {
                for (int j = 0; j < N; j++) {
                    for (int k = 0; k < N; k++) {
                        C[i][j] += A[i][k] * B[k][j];
                    }
                }
            }

            long end = System.nanoTime();

            // Calculate elapsed time in seconds
            double diff = (end - start) / 1e9;
            avgMatmulTime += diff;

            System.out.printf("Time spent for naive MatMul in Java for %dx%d matrices is: %.6f seconds%n", N, N, diff);
        }

        System.out.printf("Average time for naive MatMul in Java after %d tries for %dx%d matrices is: %.6f seconds%n",
             best_of, N, N, avgMatmulTime / best_of);
    }
}

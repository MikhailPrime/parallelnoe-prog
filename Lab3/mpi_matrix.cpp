#include <mpi.h>

#include <cstdint>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

using namespace std;

struct MatrixData {
    int n = 0;
    vector<double> values;
};

static MatrixData read_matrix(const string& filename) {
    ifstream input(filename.c_str());
    if (!input) {
        throw runtime_error("Cannot open " + filename);
    }

    MatrixData matrix;
    if (!(input >> matrix.n) || matrix.n <= 0) {
        throw runtime_error("Invalid matrix size in " + filename);
    }

    const long long element_count = 1LL * matrix.n * matrix.n;
    if (element_count > numeric_limits<int>::max()) {
        throw runtime_error("Matrix is too large for MPI int counts");
    }

    matrix.values.resize(static_cast<size_t>(element_count));
    for (size_t i = 0; i < matrix.values.size(); ++i) {
        if (!(input >> matrix.values[i])) {
            throw runtime_error("Not enough matrix values in " + filename);
        }
    }

    string extra;
    if (input >> extra) {
        throw runtime_error("Unexpected extra data in " + filename);
    }
    return matrix;
}

static uint64_t calculate_checksum(const vector<double>& values) {
    // FNV-1a over the exact binary representation of all result elements.
    uint64_t hash = 14695981039346656037ULL;
    for (size_t i = 0; i < values.size(); ++i) {
        unsigned char bytes[sizeof(double)];
        memcpy(bytes, &values[i], sizeof(double));
        for (size_t j = 0; j < sizeof(double); ++j) {
            hash ^= static_cast<uint64_t>(bytes[j]);
            hash *= 1099511628211ULL;
        }
    }
    return hash;
}

static void save_matrix(const string& filename, int n, const vector<double>& values) {
    ofstream output(filename.c_str());
    if (!output) {
        throw runtime_error("Cannot open output file: " + filename);
    }

    output << n << '\n' << setprecision(17);
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) {
            output << values[static_cast<size_t>(i) * n + j] << ' ';
        }
        output << '\n';
    }
    if (!output) {
        throw runtime_error("Failed while writing output file: " + filename);
    }
}

int main(int argc, char** argv) {
    bool save_output = true;
    string output_filename = "result.txt";
    for (int i = 1; i < argc; ++i) {
        const string argument(argv[i]);
        if (argument == "--no-save") {
            save_output = false;
        } else if (argument == "--output" && i + 1 < argc) {
            output_filename = argv[++i];
            save_output = true;
        } else {
            cerr << "Usage: " << argv[0]
                 << " [--no-save] [--output result.txt]" << endl;
            return 2;
        }
    }

    MPI_Init(&argc, &argv);

    int rank = 0;
    int process_count = 1;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &process_count);

    int n = 0;
    int input_ok = 1;
    string input_error;
    vector<double> matrix_a;
    vector<double> matrix_b;

    if (rank == 0) {
        try {
            MatrixData a = read_matrix("A.txt");
            MatrixData b = read_matrix("B.txt");
            if (a.n != b.n) {
                throw runtime_error("Matrix sizes in A.txt and B.txt do not match");
            }
            n = a.n;
            matrix_a.swap(a.values);
            matrix_b.swap(b.values);
        } catch (const exception& error) {
            input_ok = 0;
            input_error = error.what();
        }
    }

    MPI_Bcast(&input_ok, 1, MPI_INT, 0, MPI_COMM_WORLD);
    if (!input_ok) {
        if (rank == 0) {
            cerr << input_error << endl;
        }
        MPI_Abort(MPI_COMM_WORLD, 1);
        return 1;
    }

    MPI_Bcast(&n, 1, MPI_INT, 0, MPI_COMM_WORLD);
    const long long total_elements_ll = 1LL * n * n;
    if (total_elements_ll > numeric_limits<int>::max()) {
        if (rank == 0) {
            cerr << "Matrix is too large for MPI_Scatterv/MPI_Gatherv counts" << endl;
        }
        MPI_Abort(MPI_COMM_WORLD, 1);
        return 1;
    }
    const int total_elements = static_cast<int>(total_elements_ll);

    if (rank != 0) {
        matrix_b.resize(static_cast<size_t>(total_elements));
    }

    // Divide rows as evenly as possible. Every rank computes a contiguous row block.
    vector<int> counts(process_count, 0);
    vector<int> displacements(process_count, 0);
    int next_row = 0;
    for (int process = 0; process < process_count; ++process) {
        const int rows = n / process_count + (process < n % process_count ? 1 : 0);
        counts[process] = rows * n;
        displacements[process] = next_row * n;
        next_row += rows;
    }

    const int local_elements = counts[rank];
    const int local_rows = local_elements / n;
    vector<double> local_a(static_cast<size_t>(local_elements));
    vector<double> local_c(static_cast<size_t>(local_elements), 0.0);
    vector<double> result;
    if (rank == 0) {
        result.resize(static_cast<size_t>(total_elements));
    }

    MPI_Barrier(MPI_COMM_WORLD);
    const double start_time = MPI_Wtime();

    // Every rank needs the complete B matrix; A is distributed by rows.
    MPI_Bcast(matrix_b.data(), total_elements, MPI_DOUBLE, 0, MPI_COMM_WORLD);
    MPI_Scatterv(
        rank == 0 ? matrix_a.data() : 0,
        counts.data(), displacements.data(), MPI_DOUBLE,
        local_a.data(), local_elements, MPI_DOUBLE,
        0, MPI_COMM_WORLD
    );

    // Each process multiplies only its own rows. For every C[i][j], k is
    // accumulated in ascending order, as in the sequential Lab1 implementation.
    // The i-k-j loop order accesses rows of B and C contiguously in memory.
    for (int i = 0; i < local_rows; ++i) {
        double* result_row = local_c.data() + static_cast<size_t>(i) * n;
        const double* a_row = local_a.data() + static_cast<size_t>(i) * n;
        for (int k = 0; k < n; ++k) {
            const double a_value = a_row[k];
            const double* b_row = matrix_b.data() + static_cast<size_t>(k) * n;
            for (int j = 0; j < n; ++j) {
                result_row[j] += a_value * b_row[j];
            }
        }
    }

    MPI_Gatherv(
        local_c.data(), local_elements, MPI_DOUBLE,
        rank == 0 ? result.data() : 0,
        counts.data(), displacements.data(), MPI_DOUBLE,
        0, MPI_COMM_WORLD
    );

    const double local_elapsed = MPI_Wtime() - start_time;
    double elapsed_max = 0.0;
    MPI_Reduce(&local_elapsed, &elapsed_max, 1, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);

    if (rank == 0) {
        try {
            const uint64_t checksum = calculate_checksum(result);
            if (save_output) {
                save_matrix(output_filename, n, result);
            }
            cout << fixed << setprecision(6)
                 << "time_sec=" << elapsed_max
                 << " N=" << n
                 << " processes=" << process_count
                 << " checksum=" << hex << nouppercase << setw(16) << setfill('0')
                 << checksum << dec << setfill(' ') << endl;
        } catch (const exception& error) {
            cerr << error.what() << endl;
            MPI_Abort(MPI_COMM_WORLD, 1);
            return 1;
        }
    }

    MPI_Finalize();
    return 0;
}

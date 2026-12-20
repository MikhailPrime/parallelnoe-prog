#include <cuda_runtime.h>

#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace std;

void checkCuda(cudaError_t status, const char* operation) {
    if (status != cudaSuccess) {
        throw runtime_error(string(operation) + ": " + cudaGetErrorString(status));
    }
}

class Matrix {
public:
    int n;
    vector<double> cells;

    explicit Matrix(int size) : n(size), cells(static_cast<size_t>(size) * size, 0.0) {}

    void load(ifstream& stream) {
        for (size_t i = 0; i < cells.size(); ++i) {
            if (!(stream >> cells[i])) {
                throw runtime_error("Incorrect matrix data");
            }
        }
    }

    void save(ofstream& stream) const {
        stream << n << '\n' << setprecision(17);
        for (int i = 0; i < n; ++i) {
            for (int j = 0; j < n; ++j) {
                stream << cells[static_cast<size_t>(i) * n + j] << ' ';
            }
            stream << '\n';
        }
    }
};

class DeviceBuffer {
public:
    double* data;

    explicit DeviceBuffer(size_t bytes) : data(NULL) {
        checkCuda(cudaMalloc(reinterpret_cast<void**>(&data), bytes), "cudaMalloc");
    }

    ~DeviceBuffer() {
        if (data != NULL) {
            cudaFree(data);
        }
    }

private:
    DeviceBuffer(const DeviceBuffer&);
    DeviceBuffer& operator=(const DeviceBuffer&);
};

__global__ void multiplyMatrices(
    const double* a,
    const double* b,
    double* result,
    int n
) {
    const int column = blockIdx.x * blockDim.x + threadIdx.x;
    const int row = blockIdx.y * blockDim.y + threadIdx.y;

    if (row < n && column < n) {
        double sum = 0.0;
        for (int k = 0; k < n; ++k) {
            sum += a[static_cast<size_t>(row) * n + k]
                 * b[static_cast<size_t>(k) * n + column];
        }
        result[static_cast<size_t>(row) * n + column] = sum;
    }
}

int parsePositiveArgument(const string& value, const string& name) {
    size_t processed = 0;
    int number = 0;
    try {
        number = stoi(value, &processed);
    } catch (const exception&) {
        throw runtime_error("Invalid value for " + name + ": " + value);
    }
    if (processed != value.size() || number <= 0) {
        throw runtime_error("Invalid value for " + name + ": " + value);
    }
    return number;
}

int main(int argc, char* argv[]) {
    try {
        int blockX = 16;
        int blockY = 16;

        for (int i = 1; i < argc; ++i) {
            const string argument(argv[i]);
            if (argument == "--block-x" && i + 1 < argc) {
                blockX = parsePositiveArgument(argv[++i], "--block-x");
            } else if (argument == "--block-y" && i + 1 < argc) {
                blockY = parsePositiveArgument(argv[++i], "--block-y");
            } else if (argument == "--help") {
                cout << "Usage: ./matrix [--block-x N] [--block-y N]\n"
                     << "Default block size: 16x16\n";
                return 0;
            } else {
                throw runtime_error("Unknown or incomplete argument: " + argument);
            }
        }

        ifstream first("A.txt");
        ifstream second("B.txt");
        if (!first || !second) {
            throw runtime_error("Cannot open A.txt or B.txt");
        }

        int nA = 0;
        int nB = 0;
        if (!(first >> nA) || !(second >> nB) || nA <= 0 || nA != nB) {
            throw runtime_error("Cannot read matching matrix sizes");
        }

        Matrix a(nA);
        Matrix b(nA);
        Matrix result(nA);
        a.load(first);
        b.load(second);

        int deviceId = 0;
        checkCuda(cudaGetDevice(&deviceId), "cudaGetDevice");
        cudaDeviceProp deviceProperties;
        checkCuda(cudaGetDeviceProperties(&deviceProperties, deviceId), "cudaGetDeviceProperties");

        if (blockX > deviceProperties.maxThreadsDim[0]
            || blockY > deviceProperties.maxThreadsDim[1]
            || blockX * static_cast<long long>(blockY) > deviceProperties.maxThreadsPerBlock) {
            throw runtime_error("The selected block size is not supported by this GPU");
        }

        const dim3 block(static_cast<unsigned int>(blockX), static_cast<unsigned int>(blockY), 1);
        const dim3 grid(
            static_cast<unsigned int>((nA + blockX - 1) / blockX),
            static_cast<unsigned int>((nA + blockY - 1) / blockY),
            1
        );

        if (grid.x > static_cast<unsigned int>(deviceProperties.maxGridSize[0])
            || grid.y > static_cast<unsigned int>(deviceProperties.maxGridSize[1])) {
            throw runtime_error("The calculated grid size is not supported by this GPU");
        }

        const size_t matrixBytes = static_cast<size_t>(nA) * nA * sizeof(double);
        const chrono::steady_clock::time_point totalStart = chrono::steady_clock::now();

        DeviceBuffer deviceA(matrixBytes);
        DeviceBuffer deviceB(matrixBytes);
        DeviceBuffer deviceResult(matrixBytes);

        checkCuda(cudaMemcpy(deviceA.data, a.cells.data(), matrixBytes, cudaMemcpyHostToDevice), "copy A to GPU");
        checkCuda(cudaMemcpy(deviceB.data, b.cells.data(), matrixBytes, cudaMemcpyHostToDevice), "copy B to GPU");

        cudaEvent_t kernelStart;
        cudaEvent_t kernelFinish;
        checkCuda(cudaEventCreate(&kernelStart), "cudaEventCreate(start)");
        checkCuda(cudaEventCreate(&kernelFinish), "cudaEventCreate(finish)");

        checkCuda(cudaEventRecord(kernelStart), "cudaEventRecord(start)");
        multiplyMatrices<<<grid, block>>>(deviceA.data, deviceB.data, deviceResult.data, nA);
        checkCuda(cudaGetLastError(), "CUDA kernel launch");
        checkCuda(cudaEventRecord(kernelFinish), "cudaEventRecord(finish)");
        checkCuda(cudaEventSynchronize(kernelFinish), "cudaEventSynchronize");

        float kernelMilliseconds = 0.0f;
        checkCuda(cudaEventElapsedTime(&kernelMilliseconds, kernelStart, kernelFinish), "cudaEventElapsedTime");
        checkCuda(cudaEventDestroy(kernelStart), "cudaEventDestroy(start)");
        checkCuda(cudaEventDestroy(kernelFinish), "cudaEventDestroy(finish)");

        checkCuda(cudaMemcpy(result.cells.data(), deviceResult.data, matrixBytes, cudaMemcpyDeviceToHost), "copy result to CPU");
        const chrono::steady_clock::time_point totalFinish = chrono::steady_clock::now();

        ofstream output("result.txt");
        if (!output) {
            throw runtime_error("Cannot open result.txt");
        }
        result.save(output);
        output.close();
        if (!output) {
            throw runtime_error("Error while writing result.txt");
        }

        const double kernelSeconds = static_cast<double>(kernelMilliseconds) / 1000.0;
        const double totalSeconds = chrono::duration<double>(totalFinish - totalStart).count();
        const long long size = nA;

        cout << fixed << setprecision(6)
             << "kernel_time_sec=" << kernelSeconds
             << " total_time_sec=" << totalSeconds
             << " N=" << nA
             << " block_x=" << blockX
             << " block_y=" << blockY
             << " grid_x=" << grid.x
             << " grid_y=" << grid.y
             << " operations=" << 2LL * size * size * size
             << " memory_bytes=" << 3LL * size * size * static_cast<long long>(sizeof(double))
             << " device=" << deviceProperties.name << '\n';
    } catch (const exception& error) {
        cerr << error.what() << '\n';
        return 1;
    }

    return 0;
}

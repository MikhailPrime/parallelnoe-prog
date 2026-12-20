#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <string>
#include "CS149intrin.h"
#include "logger.h"

#define EXP_MAX 10
#define CLAMP_MAX 9.999999f

Logger CS149Logger;

static void usage(const char* program) {
    std::printf("Usage: %s [options]\n", program);
    std::printf("  -s <N>   Workload size (default: 16)\n");
    std::printf("  -l       Print vector instruction log\n");
    std::printf("  -?       Show this help\n");
}

static bool parseArguments(int argc, char** argv, int& size, bool& printLog) {
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "-s" || arg == "--size") {
            if (i + 1 >= argc) return false;
            char* end = nullptr;
            const long parsed = std::strtol(argv[++i], &end, 10);
            if (end == argv[i] || *end != '\0' || parsed <= 0 || parsed > 100000000L) return false;
            size = static_cast<int>(parsed);
        } else if (arg == "-l" || arg == "--log") {
            printLog = true;
        } else if (arg == "-?" || arg == "--help") {
            usage(argv[0]);
            return false;
        } else {
            return false;
        }
    }
    return true;
}

static void initValue(float* values, int* exponents, float* output, float* gold, int n) {
    for (int i = 0; i < n + VECTOR_WIDTH; ++i) {
        values[i] = -1.0f + 4.0f * static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX);
        exponents[i] = std::rand() % EXP_MAX;
        output[i] = 0.0f;
        gold[i] = 0.0f;
    }
}

static void clampedExpSerial(float* values, int* exponents, float* output, int n) {
    for (int i = 0; i < n; ++i) {
        const float x = values[i];
        const int exponent = exponents[i];
        if (exponent == 0) {
            output[i] = 1.0f;
        } else {
            float result = x;
            for (int count = exponent - 1; count > 0; --count) result *= x;
            if (result > CLAMP_MAX) result = CLAMP_MAX;
            output[i] = result;
        }
    }
}

// Required Program 2 implementation using the CS149 vector intrinsics.
// Each vector iteration handles up to VECTOR_WIDTH elements. The active mask
// makes the final partial vector safe for arbitrary N.
static void clampedExpVector(float* values, int* exponents, float* output, int n) {
    __cs149_vec_float oneFloat = _cs149_vset_float(1.0f);
    __cs149_vec_int oneInt = _cs149_vset_int(1);
    __cs149_vec_int zeroInt = _cs149_vset_int(0);
    __cs149_vec_float clampValue = _cs149_vset_float(CLAMP_MAX);

    for (int i = 0; i < n; i += VECTOR_WIDTH) {
        const int remaining = n - i;
        const int activeLanes = remaining < VECTOR_WIDTH ? remaining : VECTOR_WIDTH;
        __cs149_mask activeMask = _cs149_init_ones(activeLanes);

        __cs149_vec_float x{};
        __cs149_vec_float result = oneFloat;
        __cs149_vec_int exponent{};
        __cs149_vec_int count{};
        __cs149_mask positiveExponent = _cs149_init_ones(0);
        __cs149_mask loopMask = _cs149_init_ones(0);
        __cs149_mask clampMask = _cs149_init_ones(0);

        _cs149_vload_float(x, values + i, activeMask);
        _cs149_vload_int(exponent, exponents + i, activeMask);

        // For exponent > 0, initialize the result with x. For exponent == 0,
        // result remains 1.0, matching the serial reference implementation.
        _cs149_vgt_int(positiveExponent, exponent, zeroInt, activeMask);
        _cs149_vmove_float(result, x, positiveExponent);

        // count = exponent - 1. Lanes with count > 0 need more multiplications.
        count = exponent;
        _cs149_vsub_int(count, count, oneInt, positiveExponent);
        _cs149_vgt_int(loopMask, count, zeroInt, positiveExponent);

        while (_cs149_cntbits(loopMask) > 0) {
            _cs149_vmult_float(result, result, x, loopMask);
            _cs149_vsub_int(count, count, oneInt, loopMask);
            _cs149_vgt_int(loopMask, count, zeroInt, positiveExponent);
        }

        _cs149_vgt_float(clampMask, result, clampValue, activeMask);
        _cs149_vset_float(result, CLAMP_MAX, clampMask);
        _cs149_vstore_float(output + i, result, activeMask);
    }
}

static bool verifyResult(const float* output, const float* gold, int n) {
    constexpr float epsilon = 0.00001f;
    for (int i = 0; i < n + VECTOR_WIDTH; ++i) {
        if (std::fabs(output[i] - gold[i]) > epsilon) {
            std::printf("Wrong calculation at index %d: output=%f, gold=%f\n", i, output[i], gold[i]);
            return false;
        }
    }
    std::printf("Results matched with answer!\n");
    return true;
}

int main(int argc, char** argv) {
    int n = 16;
    bool printLog = false;
    if (!parseArguments(argc, argv, n, printLog)) {
        usage(argv[0]);
        return 1;
    }

    float* values = new float[n + VECTOR_WIDTH];
    int* exponents = new int[n + VECTOR_WIDTH];
    float* output = new float[n + VECTOR_WIDTH];
    float* gold = new float[n + VECTOR_WIDTH];

    initValue(values, exponents, output, gold, n);
    clampedExpSerial(values, exponents, gold, n);
    clampedExpVector(values, exponents, output, n);

    std::printf("CLAMPED EXPONENT (required)\n");
    const bool correct = verifyResult(output, gold, n);
    if (printLog) CS149Logger.printLog();
    CS149Logger.printStats();
    std::printf("************************ Result Verification *************************\n");
    std::printf(correct ? "Passed!!!\n" : "@@@ Failed!!!\n");

    delete[] values;
    delete[] exponents;
    delete[] output;
    delete[] gold;
    return correct ? 0 : 2;
}

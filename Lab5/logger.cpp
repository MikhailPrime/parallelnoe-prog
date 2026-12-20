#include "logger.h"
#include "CS149intrin.h"
#include <algorithm>

void Logger::addLog(const char* instruction, __cs149_mask mask, int lanes) {
    Log item;
    std::strncpy(item.instruction, instruction, MAX_INST_LEN - 1);
    item.instruction[MAX_INST_LEN - 1] = '\0';
    item.mask = 0;

    for (int i = 0; i < lanes; ++i) {
        if (mask.value[i]) {
            item.mask |= (1ULL << i);
            ++stats.utilized_lane;
        }
    }

    stats.total_lane += static_cast<unsigned long long>(lanes);
    if (lanes > 0) {
        ++stats.total_instructions;
    }
    log.push_back(item);
}

void Logger::printStats() const {
    const double utilization = stats.total_lane == 0
        ? 0.0
        : 100.0 * static_cast<double>(stats.utilized_lane) / static_cast<double>(stats.total_lane);

    std::printf("****************** Printing Vector Unit Statistics *******************\n");
    std::printf("Vector Width:              %d\n", VECTOR_WIDTH);
    std::printf("Total Vector Instructions: %llu\n", stats.total_instructions);
    std::printf("Vector Utilization:        %.1f%%\n", utilization);
    std::printf("Utilized Vector Lanes:     %llu\n", stats.utilized_lane);
    std::printf("Total Vector Lanes:        %llu\n", stats.total_lane);
}

void Logger::printLog() const {
    std::printf("***************** Printing Vector Unit Execution Log *****************\n");
    std::printf(" Instruction | Vector Lane Occupancy ('*' for active, '_' for inactive)\n");
    std::printf("------------- --------------------------------------------------------\n");
    for (const Log& item : log) {
        std::printf("%12s | ", item.instruction);
        for (int lane = 0; lane < VECTOR_WIDTH; ++lane) {
            std::printf("%c", (item.mask & (1ULL << lane)) ? '*' : '_');
        }
        std::printf("\n");
    }
}

void Logger::reset() {
    log.clear();
    stats = Statistics{};
}

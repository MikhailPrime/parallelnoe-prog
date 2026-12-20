#ifndef LOGGER_H_
#define LOGGER_H_

#include <cstdio>
#include <cstring>
#include <vector>

#define MAX_INST_LEN 32
struct __cs149_mask;

struct Log {
    char instruction[MAX_INST_LEN]{};
    unsigned long long mask = 0;
};

struct Statistics {
    unsigned long long utilized_lane = 0;
    unsigned long long total_lane = 0;
    unsigned long long total_instructions = 0;
};

class Logger {
private:
    std::vector<Log> log;
    Statistics stats{};
public:
    void addLog(const char* instruction, __cs149_mask mask, int lanes = 0);
    void printStats() const;
    void printLog() const;
    void reset();
};

#endif

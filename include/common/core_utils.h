#pragma once

#include <cinttypes>
#include <cstdint>
#include <cstddef>
#include <chrono>
#include <pthread.h>
#include <sched.h>
#include <fstream>
#include <sstream>

namespace common 
{
inline void pin_thread(int core_id) 
{ 
    cpu_set_t cpuset;
    CPU_ZERO(&cpuset);
    CPU_SET(core_id, &cpuset);
    pthread_setaffinity_np(pthread_self(), sizeof(cpu_set_t), &cpuset);
}

inline int pin_to_isolated(int idx) 
{ 
    std::ifstream f("/sys/devices/system/cpu/isolated");
    std::string line;
    if (!std::getline(f, line) || line.empty()) return -1;

    std::vector<int> cores;
    std::stringstream ss(line);
    std::string tok;
    while (std::getline(ss, tok, ',')) {
        const auto dash = tok.find('-');
        if (dash == std::string::npos) {
            cores.push_back(std::stoi(tok));
        } else {
            const int lo = std::stoi(tok.substr(0, dash));
            const int hi = std::stoi(tok.substr(dash + 1));
            for (int c = lo; c <= hi; ++c) cores.push_back(c);
        }
    }

    if (idx < 0 || static_cast<std::size_t>(idx) >= cores.size()) return -1;
    pin_thread(cores[idx]);
    return cores[idx];
}

inline uint64_t cycle_start() 
{
    uint32_t lo, hi;
    asm volatile(
        "cpuid\n\t"
        "rdtsc"
        : "=a"(lo), "=d"(hi)
        : "a"(0)
        : "rbx", "rcx"
    );
    return (static_cast<uint64_t>(hi) << 32) | lo;
}

inline uint64_t cycle_end() 
{
    uint32_t lo, hi, aux;
    asm volatile(
        "rdtscp\n\t"
        "mov %%eax, %0\n\t"
        "mov %%edx, %1\n\t"
        "cpuid"
        : "=r"(lo), "=r"(hi), "=c"(aux)
        :
        : "rax", "rbx", "rdx"
    );
    return (static_cast<uint64_t>(hi) << 32) | lo;
}

inline uint64_t time_now_ns() 
{
    using namespace std::chrono;
    return static_cast<uint64_t>(
        duration_cast<nanoseconds>(steady_clock::now().time_since_epoch()).count());
}

}
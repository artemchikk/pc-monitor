#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>

class Monitor {
public:
    Monitor();
    std::string getStatsJson();

private:
    struct CpuTimes {
        std::uint64_t user{};
        std::uint64_t nice{};
        std::uint64_t system{};
        std::uint64_t idle{};
        std::uint64_t iowait{};
        std::uint64_t irq{};
        std::uint64_t softirq{};
        std::uint64_t steal{};
        std::uint64_t total() const;
        std::uint64_t busy() const;
    };
    CpuTimes prevCpu_;
    std::unordered_map<int, std::uint64_t> prevProc_;
    static CpuTimes readCpu();
};

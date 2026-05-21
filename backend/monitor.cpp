#include "monitor.hpp"
#include <pwd.h>
#include <sys/stat.h>
#include <unistd.h>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

namespace fs = std::filesystem;
using namespace std;

struct MemoryInfo {
    uint64_t totalKb{};
    uint64_t usedKb{};
    uint64_t freeKb{};
    uint64_t swapTotalKb{};
    uint64_t swapUsedKb{};
};

struct Process {
    int pid{};
    string name;
    string user;
    uint64_t cpuTicks{};
    uint64_t rssKb{};
};

uint64_t Monitor::CpuTimes::total() const {
    return user + nice + system + idle + iowait + irq + softirq + steal;
}

uint64_t Monitor::CpuTimes::busy() const {
    return total() - idle - iowait;
}

Monitor::CpuTimes Monitor::readCpu() {
    ifstream file("/proc/stat");
    string label;
    CpuTimes times;

    // первая строка /proc/stat содержит общие счетчики времени CPU
    file >> label
         >> times.user
         >> times.nice
         >> times.system
         >> times.idle
         >> times.iowait
         >> times.irq
         >> times.softirq
         >> times.steal;
    return times;
}

static MemoryInfo readMemory() {
    ifstream file("/proc/meminfo");
    uint64_t total = 0;
    uint64_t available = 0;
    uint64_t free = 0;
    uint64_t swapTotal = 0;
    uint64_t swapFree = 0;
    string line;
    while (getline(file, line)) {
        istringstream iss(line);
        string key;
        uint64_t value = 0;
        iss >> key >> value;

        if (key == "MemTotal:") total = value;
        else if (key == "MemAvailable:") available = value;
        else if (key == "MemFree:") free = value;
        else if (key == "SwapTotal:") swapTotal = value;
        else if (key == "SwapFree:") swapFree = value;
    }
    MemoryInfo memory;
    memory.totalKb = total;
    memory.usedKb = total > available ? total - available : 0;
    memory.freeKb = free;
    memory.swapTotalKb = swapTotal;
    memory.swapUsedKb = swapTotal > swapFree ? swapTotal - swapFree : 0;
    return memory;
}

static double readDisk() {
    error_code error;
    auto space = fs::space("/", error);
    if (error || space.capacity == 0) {
        return 0.0;
    }

    // сколько места занято в корневом разделе
    auto used = space.capacity - space.available;
    return 100.0 * static_cast<double>(used) / static_cast<double>(space.capacity);
}

static string jsonString(const string& text) {
    string result = "\"";

    // кавычки и обратный слеш экранируем
    for (char c : text) {
        if (c == '"' || c == '\\') {
            result += '\\';
        }
        result += c;
    }
    result += '"';
    return result;
}

static bool readProcess(const fs::path& dir, Process& process) {
    ifstream file(dir / "stat");
    if (!file) return false;

    string text((istreambuf_iterator<char>(file)), {});
    const auto open = text.find('(');
    const auto close = text.rfind(')');
    if (open == string::npos || close == string::npos || close <= open) return false;

    try {
        process.pid = stoi(text.substr(0, open));
    } catch (...) {
        return false;
    }
    process.name = text.substr(open + 1, close - open - 1);

    // в /proc/[pid]/stat имя процесса находится в скобках, дальше идут числа
    istringstream iss(text.substr(close + 2));
    string skip;
    uint64_t utime = 0;
    uint64_t stime = 0;
    uint64_t rss = 0;

    // после имени процесса нужны только поля 14, 15 и 24
    // utime, stime, rss
    for (int i = 3; i <= 13; ++i) iss >> skip;
    iss >> utime >> stime;
    for (int i = 16; i <= 23; ++i) iss >> skip;
    iss >> rss;
    if (iss.fail()) return false;

    process.cpuTicks = utime + stime;
    process.rssKb = rss * static_cast<uint64_t>(sysconf(_SC_PAGESIZE) / 1024);
    struct stat info {};
    if (::stat(dir.c_str(), &info) == 0) {
        if (auto* user = getpwuid(info.st_uid)) process.user = user->pw_name;
        else process.user = to_string(info.st_uid);
    }
    return true;
}

Monitor::Monitor() : prevCpu_(readCpu()) {}

string Monitor::getStatsJson() {
    const CpuTimes currentCpu = readCpu();

    // CPU разница между текущим и предыдущим снимком
    const uint64_t cpuDiff = currentCpu.total() - prevCpu_.total();
    const double cpuPercent = cpuDiff > 0 ? 100.0 * (currentCpu.busy() - prevCpu_.busy()) / static_cast<double>(cpuDiff) : 0.0;
    const MemoryInfo memory = readMemory();
    const double diskPercent = readDisk();
    ostringstream processesJson;
    processesJson << "[";

    bool first = true;
    unordered_map<int, uint64_t> nextProc;
    error_code error;

    for (const auto& entry : fs::directory_iterator("/proc", error)) {
        if (!entry.is_directory(error)) continue;

        const string pidDirName = entry.path().filename().string();
        if (pidDirName.empty() || !isdigit(static_cast<unsigned char>(pidDirName[0]))) continue;

        Process process;
        if (!readProcess(entry.path(), process)) continue;

        double processCpu = 0.0;

        // для процесса тоже разница, сколько тиков прибавилось с прошлого запроса
        if (auto it = prevProc_.find(process.pid); it != prevProc_.end() && cpuDiff > 0) {
            processCpu = 100.0 * (process.cpuTicks - it->second) / static_cast<double>(cpuDiff);
        }

        nextProc[process.pid] = process.cpuTicks;
        if (!first) processesJson << ",";
        first = false;

        processesJson << "{"
                      << "\"pid\":" << process.pid << ","
                      << "\"user\":" << jsonString(process.user) << ","
                      << "\"name\":" << jsonString(process.name) << ","
                      << "\"cpu\":" << processCpu << ","
                      << "\"mem\":" << (memory.totalKb > 0 ? 100.0 * process.rssKb / memory.totalKb : 0.0) << ","
                      << "\"rss_kb\":" << process.rssKb
                      << "}";
    }

    processesJson << "]";
    prevCpu_ = currentCpu;
    prevProc_ = move(nextProc);

    // все данные одним запросом, один ответ
    ostringstream json;
    json << "{"
         << "\"cpu\":" << cpuPercent << ","
         << "\"disk\":" << diskPercent << ","
         << "\"memory\":{"
         << "\"total_kb\":" << memory.totalKb << ","
         << "\"used_kb\":" << memory.usedKb << ","
         << "\"free_kb\":" << memory.freeKb << ","
         << "\"swap_total_kb\":" << memory.swapTotalKb << ","
         << "\"swap_used_kb\":" << memory.swapUsedKb
         << "},"
         << "\"processes\":" << processesJson.str()
         << "}";
    return json.str();
}
// EventLog.h - thread-safe log used by every module (SHARED FILE)
// The Performance Analyzer calculates all results from this log.
#pragma once
#include <chrono>
#include <mutex>
#include <string>
#include <vector>

namespace artpm {

struct LogEvent {
    long        seq = 0;      // order number
    long        tick = 0;     // simulated time
    long        wallMs = 0;   // real time since log creation (for telemetry threads)
    long        wallMicros = 0; // same, in microseconds
    std::string module;       // "SCHED", "MEM", "TELEMETRY", "SYNC", "SIM"
    std::string kind;         // e.g. "DISPATCH", "PAGE_FAULT"
    int         pid = -1;
    std::string message;
};

class EventLog {
public:
    EventLog();
    void add(long tick, const std::string& module, const std::string& kind,
             int pid, const std::string& message);
    std::vector<LogEvent> snapshot() const;
    std::vector<LogEvent> since(size_t index) const;   // events from index onward
    size_t size() const;
    int countKind(const std::string& kind) const;
    bool saveCsv(const std::string& path) const;
    void clear();

private:
    mutable std::mutex mutex_;                         // protects events_
    std::vector<LogEvent> events_;
    std::chrono::steady_clock::time_point start_;
};

}  // namespace artpm

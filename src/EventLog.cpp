#include "EventLog.h"
#include <fstream>

namespace artpm {

EventLog::EventLog() : start_(std::chrono::steady_clock::now()) {}

void EventLog::add(long tick, const std::string& module, const std::string& kind,
                   int pid, const std::string& message) {
    auto now = std::chrono::steady_clock::now();
    std::lock_guard<std::mutex> lock(mutex_);
    LogEvent e;
    e.seq = static_cast<long>(events_.size());
    e.tick = tick;
    e.wallMicros = std::chrono::duration_cast<std::chrono::microseconds>(now - start_).count();
    e.wallMs = e.wallMicros / 1000;
    e.module = module;
    e.kind = kind;
    e.pid = pid;
    e.message = message;
    events_.push_back(e);
}

std::vector<LogEvent> EventLog::snapshot() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return events_;
}

std::vector<LogEvent> EventLog::since(size_t index) const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (index >= events_.size()) return {};
    return std::vector<LogEvent>(events_.begin() + index, events_.end());
}

size_t EventLog::size() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return events_.size();
}

int EventLog::countKind(const std::string& kind) const {
    std::lock_guard<std::mutex> lock(mutex_);
    int count = 0;
    for (const auto& e : events_) if (e.kind == kind) ++count;
    return count;
}

bool EventLog::saveCsv(const std::string& path) const {
    std::ofstream out(path);
    if (!out) return false;
    out << "seq,tick,wall_us,module,kind,pid,message\n";
    for (const auto& e : snapshot()) {
        out << e.seq << ',' << e.tick << ',' << e.wallMicros << ',' << e.module << ','
            << e.kind << ',' << e.pid << ",\"" << e.message << "\"\n";
    }
    return true;
}

void EventLog::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    events_.clear();
}

}  // namespace artpm

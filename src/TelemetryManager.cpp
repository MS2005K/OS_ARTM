#include "TelemetryManager.h"
#include <chrono>

namespace artpm {

TelemetryManager::TelemetryManager(EventLog& log, int wallMicrosPerTick)
    : log_(log), sync_(log), wallMicrosPerTick_(wallMicrosPerTick) {}

TelemetryManager::~TelemetryManager() { shutdown(); }

void TelemetryManager::submit(int pid, int durationTicks) {
    ++pending_;
    log_.add(tick_, "TELEMETRY", "REQUEST", pid, "thread started, needs " + std::to_string(durationTicks) + " ticks");
    threads_.emplace_back(&TelemetryManager::worker, this, pid, durationTicks);
}

void TelemetryManager::worker(int pid, int durationTicks) {
    sync_.acquire(pid, tick_);                       // may block while another thread owns the channel
    std::this_thread::sleep_for(std::chrono::microseconds(
        static_cast<long long>(durationTicks) * wallMicrosPerTick_));   // "transmitting"
    sync_.release(pid, tick_);
    {
        std::lock_guard<std::mutex> lock(doneMutex_);
        finished_.push_back(pid);
    }
    --pending_;
}

std::vector<int> TelemetryManager::collectFinished() {
    std::lock_guard<std::mutex> lock(doneMutex_);
    std::vector<int> out;
    out.swap(finished_);
    return out;
}

void TelemetryManager::shutdown() {
    for (auto& t : threads_) if (t.joinable()) t.join();
    threads_.clear();
}

}  // namespace artpm

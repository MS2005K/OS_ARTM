// TelemetryManager.h - real worker threads that use the shared channel (MEMBER 1)
//
// Simulated vs real: CPU scheduling runs on a simulated clock (ticks), but every
// telemetry request here is a REAL std::thread that really blocks on the semaphore.
// The simulator moves a process to Waiting, starts a thread, and wakes the process
// when the thread reports "finished".
#pragma once
#include <atomic>
#include <mutex>
#include <thread>
#include <vector>
#include "EventLog.h"
#include "SynchronizationManager.h"

namespace artpm {

class TelemetryManager {
public:
    TelemetryManager(EventLog& log, int wallMicrosPerTick);
    ~TelemetryManager();

    void setTick(long tick) { tick_ = tick; }
    void submit(int pid, int durationTicks);        // start a worker thread for this request
    std::vector<int> collectFinished();             // PIDs whose transmission is done
    int  pendingRequests() const { return pending_; }
    void shutdown();                                // joins every thread (safe to call twice)

    SynchronizationManager& sync() { return sync_; }

private:
    void worker(int pid, int durationTicks);

    EventLog& log_;
    SynchronizationManager sync_;
    int wallMicrosPerTick_;
    std::atomic<long> tick_{0};
    std::atomic<int> pending_{0};
    std::mutex doneMutex_;                          // protects finished_
    std::vector<int> finished_;
    std::vector<std::thread> threads_;              // only touched by the simulation thread
};

}  // namespace artpm

// Simulator.h - ties scheduler, memory, telemetry threads together (MEMBER 2 owns integration)
//
// Two modes run the SAME workload for a fair comparison:
//   FCFS_FIXED   : non-preemptive FCFS, every process gets ALL its pages at admission
//   MLFQ_PAGING  : preemptive 3-level MLFQ + demand paging + LRU
// Time is simulated in ticks; telemetry requests are real threads.
#pragma once
#include <deque>
#include <vector>
#include "EventLog.h"
#include "MemoryManager.h"
#include "MLFQScheduler.h"
#include "ProcessManager.h"
#include "TelemetryManager.h"

namespace artpm {

enum class SchedulingMode { FCFS_FIXED, MLFQ_PAGING };

class Simulator {
public:
    Simulator(SchedulingMode mode, int wallMicrosPerTick = 300);

    int  loadWorkload(const std::vector<ProcessSpec>& specs);   // returns how many were accepted
    void run(long maxTicks = 100000);

    // Step-wise API (used by the GUI controller). run() is implemented with these.
    bool step(bool pace = true);                       // executes exactly one tick
    bool done(long maxTicks = 100000) const;           // all processes finished or tick limit reached
    void finish();                                     // joins telemetry threads, logs SIM END (idempotent)
    int  runningPid() const { return running_; }

    EventLog& log() { return log_; }
    ProcessManager& processes() { return pm_; }
    MemoryManager& memory() { return mem_; }
    MLFQScheduler& scheduler() { return mlfq_; }
    TelemetryManager& telemetry() { return telemetry_; }
    long totalTicks() const { return tick_; }
    double peakMemoryUtilization() const { return peakMemory_; }
    SchedulingMode mode() const { return mode_; }

private:
    void wakeBlockedProcesses();
    void admitArrivals();
    void makeReady(int pid);
    void dispatchIfIdle();
    void executeCpuTick();
    void runProcessOneTick();
    int  accessesPerTick(ProcessType t) const;
    int  workingSetSize(const PCB& p) const;

    SchedulingMode mode_;
    int wallMicros_;
    EventLog log_;                 // declaration order = construction order
    ProcessManager pm_;
    MLFQScheduler mlfq_;
    MemoryManager mem_;
    TelemetryManager telemetry_;

    std::deque<int> fcfsQueue_;
    long tick_ = 0;
    int running_ = -1;
    int lastDispatched_ = -1;
    int overheadLeft_ = 0;
    double peakMemory_ = 0;
    bool finished_ = false;
};

}  // namespace artpm

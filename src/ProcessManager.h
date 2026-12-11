// ProcessManager.h - creates processes and owns all PCBs (MEMBER 1)
// Used only from the simulation thread (telemetry worker threads never touch it).
#pragma once
#include <map>
#include <string>
#include <vector>
#include "Common.h"
#include "EventLog.h"
#include "PCB.h"

namespace artpm {

struct ProcessSpec {
    std::string name;
    ProcessType type = ProcessType::Navigation;
    int arrivalTime = 0;
    int burstTime = 5;
    int priority = -1;          // -1 = use default queue of the type
    int numPages = 10;
    int telemetryEvery = 0;
    int telemetryDuration = 0;
};

class ProcessManager {
public:
    explicit ProcessManager(EventLog& log);

    int  createProcess(const ProcessSpec& spec);          // returns PID, or -1 if invalid
    PCB* find(int pid);
    const PCB* find(int pid) const;
    std::vector<int> allPids() const;                     // in creation order

    bool changeState(int pid, ProcessState next, long now);   // checks allowed transitions
    bool terminate(int pid, long now);                    // user/forced termination
    std::vector<int> admitArrivals(long now);             // New processes whose arrival <= now
    int addLiveProcess(const ProcessSpec& spec, long now);
    void accountWaiting();                                // call once per tick

    int  total() const;
    int  countInState(ProcessState s) const;
    bool allFinished() const;
    void reset();

    // per-process metrics (valid after the process finished / started)
    int turnaroundTime(int pid) const;   // finish - arrival
    int responseTime(int pid) const;     // first run - arrival

private:
    bool isAllowed(ProcessState from, ProcessState to) const;
    void recordCreated(const ProcessSpec& spec, const PCB& p);

    EventLog& log_;
    std::map<int, PCB> table_;           // PID -> PCB (map keeps pointers stable)
    std::vector<int> order_;
    int nextPid_ = 1;
};

}  // namespace artpm

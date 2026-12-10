#include "Simulator.h"
#include <algorithm>
#include <chrono>
#include <thread>

namespace artpm {

Simulator::Simulator(SchedulingMode mode, int wallMicrosPerTick)
    : mode_(mode), wallMicros_(wallMicrosPerTick), pm_(log_), mlfq_(pm_, log_),
      mem_(log_), telemetry_(log_, wallMicrosPerTick) {}

int Simulator::loadWorkload(const std::vector<ProcessSpec>& specs) {
    int accepted = 0;
    for (const ProcessSpec& s : specs)
        if (pm_.createProcess(s) > 0) ++accepted;
    return accepted;
}

// How many memory pages one CPU tick touches (image processing streams a lot of data).
int Simulator::accessesPerTick(ProcessType t) const {
    if (t == ProcessType::FlightControl) return 4;
    if (t == ProcessType::Navigation) return 8;
    return 160;
}

// Flight/navigation reuse a small "hot" set of pages; image processing walks its whole buffer.
int Simulator::workingSetSize(const PCB& p) const {
    if (p.type == ProcessType::FlightControl) return std::min(p.numPages, 16);
    if (p.type == ProcessType::Navigation) return std::min(p.numPages, 64);
    return p.numPages;
}

void Simulator::run(long maxTicks) {
    tick_ = 0;
    while (!done(maxTicks)) step(true);
    finish();
}

bool Simulator::done(long maxTicks) const {
    return pm_.allFinished() || tick_ >= maxTicks;
}

bool Simulator::step(bool pace) {
    auto stepStart = std::chrono::steady_clock::now();
    telemetry_.setTick(tick_);

    wakeBlockedProcesses();
    admitArrivals();
    if (mode_ == SchedulingMode::MLFQ_PAGING) {
        mlfq_.ageAndBoost(tick_);
        if (running_ != -1 && mlfq_.shouldPreempt(running_)) {     // preemption
            mlfq_.preempted(running_, tick_);
            running_ = -1;
        }
    }
    dispatchIfIdle();
    executeCpuTick();
    pm_.accountWaiting();
    peakMemory_ = std::max(peakMemory_, mem_.utilizationPercent());
    ++tick_;
    if (pace) std::this_thread::sleep_until(stepStart + std::chrono::microseconds(wallMicros_));
    return true;
}

void Simulator::finish() {
    if (finished_) return;
    finished_ = true;
    telemetry_.shutdown();                                            // all threads end safely
    log_.add(tick_, "SIM", "END", -1, "simulation finished");
}

void Simulator::makeReady(int pid) {
    if (mode_ == SchedulingMode::MLFQ_PAGING) {
        mlfq_.addReady(pid, tick_);
    } else if (pm_.changeState(pid, ProcessState::Ready, tick_)) {
        pm_.find(pid)->readySince = static_cast<int>(tick_);
        fcfsQueue_.push_back(pid);
    }
}

void Simulator::wakeBlockedProcesses() {
    for (int pid : telemetry_.collectFinished()) {                    // real thread finished
        PCB* p = pm_.find(pid);
        if (p && p->state == ProcessState::Waiting && p->waitTicksLeft == -1) {
            p->waitTicksLeft = 0;
            makeReady(pid);
        }
    }
    for (int pid : pm_.allPids()) {                                   // page-fault delay finished
        PCB* p = pm_.find(pid);
        if (p->state == ProcessState::Waiting && p->waitTicksLeft > 0) {
            --p->waitTicksLeft;
            if (p->waitTicksLeft == 0) makeReady(pid);
        }
    }
}

void Simulator::admitArrivals() {
    for (int pid : pm_.admitArrivals(tick_)) {
        PCB* p = pm_.find(pid);
        if (mode_ == SchedulingMode::MLFQ_PAGING) {
            mem_.createAddressSpace(pid, p->numPages);                // nothing loaded yet
            makeReady(pid);
        } else if (mem_.allocateFixed(pid, p->numPages)) {            // needs ALL frames now
            makeReady(pid);
        }                                                             // else: stays New, retried next tick
    }
}

void Simulator::dispatchIfIdle() {
    if (running_ != -1) return;
    int pid = -1;
    if (mode_ == SchedulingMode::MLFQ_PAGING) {
        pid = mlfq_.pickNext(tick_);
    } else if (!fcfsQueue_.empty()) {
        pid = fcfsQueue_.front();
        fcfsQueue_.pop_front();
        PCB* p = pm_.find(pid);
        pm_.changeState(pid, ProcessState::Running, tick_);
        ++p->timesDispatched;
        if (p->firstRunTime < 0) p->firstRunTime = static_cast<int>(tick_);
        log_.add(tick_, "SCHED", "DISPATCH", pid, "FCFS");
    }
    if (pid == -1) return;
    running_ = pid;
    if (lastDispatched_ != -1 && lastDispatched_ != pid) {            // context switch
        overheadLeft_ = CONTEXT_SWITCH_COST;
        log_.add(tick_, "SCHED", "CONTEXT_SWITCH", pid,
                 "from pid " + std::to_string(lastDispatched_));
    }
    lastDispatched_ = pid;
}

void Simulator::executeCpuTick() {
    if (overheadLeft_ > 0) {
        --overheadLeft_;
        log_.add(tick_, "CPU", "CPU_OVERHEAD", running_, "context switch cost");
    } else if (running_ == -1) {
        log_.add(tick_, "CPU", "CPU_IDLE", -1, "nothing ready");
    } else {
        runProcessOneTick();
    }
}

void Simulator::runProcessOneTick() {
    int pid = running_;
    PCB* p = pm_.find(pid);
    log_.add(tick_, "CPU", "CPU_BUSY", pid, p->name);

    // 1. memory accesses of this tick
    int executed = p->burstTime - p->remainingTime;
    int perTick = accessesPerTick(p->type);
    int workingSet = workingSetSize(*p);
    long faultsBefore = mem_.faultsOf(pid);
    int touchesPerPage = (p->type == ProcessType::ImageProcessing) ? 2 : 1;   // a scan touches a page twice
    for (int i = 0; i < perTick; ++i)
        mem_.access(pid, ((executed * perTick + i) / touchesPerPage) % workingSet, tick_);
    long newFaults = mem_.faultsOf(pid) - faultsBefore;
    p->pageFaults += static_cast<int>(newFaults);

    // 2. do one tick of CPU work
    --p->remainingTime;
    ++p->cpuSinceTelemetry;
    ++p->quantumUsed;

    if (p->remainingTime == 0) {                                      // finished
        pm_.terminate(pid, tick_ + 1);
        mem_.freeAddressSpace(pid);
        log_.add(tick_, "SCHED", "FINISH", pid, p->name);
        running_ = -1;
        return;
    }
    if (newFaults > 0) {                                              // wait for the "disk"
        p->waitTicksLeft = PAGE_FAULT_PENALTY;
        pm_.changeState(pid, ProcessState::Waiting, tick_ + 1);
        log_.add(tick_, "MEM", "PAGE_FAULT_WAIT", pid, std::to_string(newFaults) + " faults this tick");
        running_ = -1;
        return;
    }
    if (p->telemetryEvery > 0 && p->cpuSinceTelemetry >= p->telemetryEvery) {   // I/O request
        p->cpuSinceTelemetry = 0;
        p->waitTicksLeft = -1;                                        // -1 = waiting for a thread
        pm_.changeState(pid, ProcessState::Waiting, tick_ + 1);
        telemetry_.submit(pid, p->telemetryDuration);
        running_ = -1;
        return;
    }
    if (mode_ == SchedulingMode::MLFQ_PAGING && p->quantumUsed >= TIME_QUANTUM[p->currentQueue]) {
        mlfq_.quantumExpired(pid, tick_ + 1);                         // demote
        running_ = -1;
    }
}

}  // namespace artpm

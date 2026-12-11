#include "ProcessManager.h"

namespace artpm {

ProcessManager::ProcessManager(EventLog& log) : log_(log) {}

int ProcessManager::createProcess(const ProcessSpec& spec) {
    if (spec.name.empty() || spec.burstTime < 1 || spec.arrivalTime < 0 || spec.numPages < 1)
        return -1;
    if (spec.priority < -1 || spec.priority >= NUM_QUEUES) return -1;
    if (spec.telemetryEvery < 0 || spec.telemetryDuration < 0) return -1;

    PCB p;
    p.pid = nextPid_++;
    p.name = spec.name;
    p.type = spec.type;
    p.arrivalTime = spec.arrivalTime;
    p.burstTime = spec.burstTime;
    p.remainingTime = spec.burstTime;
    p.priority = (spec.priority >= 0) ? spec.priority : defaultQueueFor(spec.type);
    p.currentQueue = p.priority;
    p.numPages = spec.numPages;
    p.telemetryEvery = spec.telemetryEvery;
    p.telemetryDuration = spec.telemetryDuration;
    p.state = ProcessState::New;

    table_[p.pid] = p;
    order_.push_back(p.pid);
    recordCreated(spec, table_[p.pid]);
    return p.pid;
}

PCB* ProcessManager::find(int pid) {
    auto it = table_.find(pid);
    return it == table_.end() ? nullptr : &it->second;
}
const PCB* ProcessManager::find(int pid) const {
    auto it = table_.find(pid);
    return it == table_.end() ? nullptr : &it->second;
}

std::vector<int> ProcessManager::allPids() const { return order_; }

// Allowed moves: New->Ready, Ready->Running, Running->Ready/Waiting,
// Waiting->Ready, and any live state -> Terminated.
bool ProcessManager::isAllowed(ProcessState from, ProcessState to) const {
    if (from == ProcessState::Terminated) return false;
    if (to == ProcessState::Terminated) return true;
    switch (from) {
        case ProcessState::New:     return to == ProcessState::Ready;
        case ProcessState::Ready:   return to == ProcessState::Running;
        case ProcessState::Running: return to == ProcessState::Ready || to == ProcessState::Waiting;
        case ProcessState::Waiting: return to == ProcessState::Ready;
        default:                    return false;
    }
}

bool ProcessManager::changeState(int pid, ProcessState next, long now) {
    PCB* p = find(pid);
    if (!p || !isAllowed(p->state, next)) return false;
    log_.add(now, "PROC", "STATE", pid, toString(p->state) + " -> " + toString(next));
    p->state = next;
    if (next == ProcessState::Terminated) p->finishTime = static_cast<int>(now);
    return true;
}

bool ProcessManager::terminate(int pid, long now) {
    return changeState(pid, ProcessState::Terminated, now);
}

void ProcessManager::recordCreated(const ProcessSpec& spec, const PCB& p) {
    log_.add(spec.arrivalTime, "PROC", "CREATE", p.pid,
             p.name + " (" + toString(p.type) + ") burst=" + std::to_string(p.burstTime));
}

int ProcessManager::addLiveProcess(const ProcessSpec& spec, long now) {
    ProcessSpec live = spec;
    live.arrivalTime = static_cast<int>(now);
    int pid = createProcess(live);
    if (pid < 0) return -1;
    PCB* p = find(pid);
    if (!p) return -1;
    p->arrivalTime = static_cast<int>(now);
    log_.add(now, "PROC", "LIVE_CREATE", pid, p->name + " admitted while simulation was running");
    return pid;
}
std::vector<int> ProcessManager::admitArrivals(long now) {
    std::vector<int> admitted;
    for (int pid : order_) {
        const PCB& p = table_[pid];
        if (p.state == ProcessState::New && p.arrivalTime <= now) admitted.push_back(pid);
    }
    return admitted;
}

void ProcessManager::accountWaiting() {
    for (auto& entry : table_) {
        PCB& p = entry.second;
        if (p.state == ProcessState::Ready)   ++p.readyWaitTime;
        if (p.state == ProcessState::Waiting) ++p.blockedTime;
    }
}

int ProcessManager::total() const { return static_cast<int>(table_.size()); }

int ProcessManager::countInState(ProcessState s) const {
    int n = 0;
    for (const auto& entry : table_) if (entry.second.state == s) ++n;
    return n;
}

bool ProcessManager::allFinished() const {
    for (const auto& entry : table_)
        if (entry.second.state != ProcessState::Terminated) return false;
    return !table_.empty();
}

void ProcessManager::reset() {
    table_.clear();
    order_.clear();
    nextPid_ = 1;
}

int ProcessManager::turnaroundTime(int pid) const {
    const PCB* p = find(pid);
    return (p && p->finishTime >= 0) ? p->finishTime - p->arrivalTime : -1;
}
int ProcessManager::responseTime(int pid) const {
    const PCB* p = find(pid);
    return (p && p->firstRunTime >= 0) ? p->firstRunTime - p->arrivalTime : -1;
}

}  // namespace artpm

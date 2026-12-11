#include "MLFQScheduler.h"
#include <algorithm>

namespace artpm {

MLFQScheduler::MLFQScheduler(ProcessManager& pm, EventLog& log) : pm_(pm), log_(log) {}

void MLFQScheduler::addReady(int pid, long now) {
    PCB* p = pm_.find(pid);
    if (!p) return;
    if (!pm_.changeState(pid, ProcessState::Ready, now)) return;
    p->readySince = static_cast<int>(now);
    p->quantumUsed = 0;
    queues_[p->currentQueue].push_back(pid);
    log_.add(now, "SCHED", "ENQUEUE", pid, "joined Q" + std::to_string(p->currentQueue));
}

int MLFQScheduler::pickNext(long now) {
    for (int level = 0; level < NUM_QUEUES; ++level) {
        if (queues_[level].empty()) continue;
        // Inside one queue the most critical class goes first (flight < navigation < image);
        // processes of the same class keep FIFO order.
        auto best = queues_[level].begin();
        for (auto it = queues_[level].begin(); it != queues_[level].end(); ++it)
            if (pm_.find(*it)->priority < pm_.find(*best)->priority) best = it;
        int pid = *best;
        queues_[level].erase(best);
        PCB* p = pm_.find(pid);
        pm_.changeState(pid, ProcessState::Running, now);
        p->quantumUsed = 0;
        ++p->timesDispatched;
        if (p->firstRunTime < 0) p->firstRunTime = static_cast<int>(now);
        log_.add(now, "SCHED", "DISPATCH", pid,
                 "from Q" + std::to_string(level) + ", quantum=" + std::to_string(TIME_QUANTUM[level]));
        return pid;
    }
    return -1;
}

bool MLFQScheduler::shouldPreempt(int runningPid) const {
    const PCB* p = pm_.find(runningPid);
    if (!p) return false;
    for (int level = 0; level < p->currentQueue; ++level)
        if (!queues_[level].empty()) return true;
    for (int pid : queues_[p->currentQueue])          // same queue, but a more critical class waits
        if (pm_.find(pid)->priority < p->priority) return true;
    return false;
}

void MLFQScheduler::preempted(int pid, long now) {
    PCB* p = pm_.find(pid);
    if (!p || !pm_.changeState(pid, ProcessState::Ready, now)) return;
    p->readySince = static_cast<int>(now);
    queues_[p->currentQueue].push_front(pid);
    ++preemptions_;
    log_.add(now, "SCHED", "PREEMPT", pid, "preempted by higher queue, back in Q" + std::to_string(p->currentQueue));
}

void MLFQScheduler::quantumExpired(int pid, long now) {
    PCB* p = pm_.find(pid);
    if (!p) return;
    if (p->currentQueue < NUM_QUEUES - 1) {
        ++p->currentQueue;
        ++demotions_;
        log_.add(now, "SCHED", "DEMOTE", pid, "quantum used, moved to Q" + std::to_string(p->currentQueue));
    }
    addReady(pid, now);
}

void MLFQScheduler::ageAndBoost(long now) {
    // Periodic boost: everybody (except the running process) returns to Q0.
    if (now > 0 && now % BOOST_INTERVAL == 0) {
        for (int pid : pm_.allPids()) {
            PCB* p = pm_.find(pid);
            if (p->state == ProcessState::Terminated || p->state == ProcessState::New ||
                p->state == ProcessState::Running || p->currentQueue == 0) continue;
            remove(pid);
            p->currentQueue = 0;
            if (p->state == ProcessState::Ready) {
                queues_[0].push_back(pid);
                p->readySince = static_cast<int>(now);
            }
            log_.add(now, "SCHED", "BOOST", pid, "priority boost to Q0");
        }
        ++boosts_;
        return;
    }
    // Aging: promote one level if waiting too long in Ready.
    for (int level = 1; level < NUM_QUEUES; ++level) {
        std::vector<int> toPromote;
        for (int pid : queues_[level])
            if (now - pm_.find(pid)->readySince >= AGING_LIMIT) toPromote.push_back(pid);
        for (int pid : toPromote) {
            remove(pid);
            PCB* p = pm_.find(pid);
            p->currentQueue = level - 1;
            p->readySince = static_cast<int>(now);
            queues_[level - 1].push_back(pid);
            ++agingPromotions_;
            log_.add(now, "SCHED", "AGING", pid, "waited too long, promoted to Q" + std::to_string(level - 1));
        }
    }
}

void MLFQScheduler::remove(int pid) {
    for (int level = 0; level < NUM_QUEUES; ++level) {
        auto it = std::find(queues_[level].begin(), queues_[level].end(), pid);
        if (it != queues_[level].end()) queues_[level].erase(it);
    }
}

void MLFQScheduler::reset() {
    for (auto& q : queues_) q.clear();
    demotions_ = agingPromotions_ = boosts_ = preemptions_ = 0;
}

int MLFQScheduler::quantumFor(int level) const { return TIME_QUANTUM[level]; }
std::vector<int> MLFQScheduler::queueContents(int level) const {
    return std::vector<int>(queues_[level].begin(), queues_[level].end());
}
int MLFQScheduler::queueSize(int level) const { return static_cast<int>(queues_[level].size()); }
int MLFQScheduler::readyCount() const {
    int n = 0;
    for (const auto& q : queues_) n += static_cast<int>(q.size());
    return n;
}

}  // namespace artpm

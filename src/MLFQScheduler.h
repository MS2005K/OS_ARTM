// MLFQScheduler.h - 3-level preemptive Multi-Level Feedback Queue (MEMBER 1)
//
// Rules in simple words:
//  1. Always run a process from the highest non-empty queue (Q0 > Q1 > Q2).
//  2. Each queue has its own time quantum (Q0=2, Q1=4, Q2=8 ticks).
//  3. If a process uses its whole quantum it is demoted one level.
//  4. If a higher queue gets a process, the running one is preempted.
//  5. A process waiting too long in Ready is promoted (aging).
//  6. Every BOOST_INTERVAL ticks everybody goes back to Q0 (starvation prevention).
#pragma once
#include <deque>
#include <vector>
#include "Common.h"
#include "EventLog.h"
#include "ProcessManager.h"

namespace artpm {

class MLFQScheduler {
public:
    MLFQScheduler(ProcessManager& pm, EventLog& log);

    void addReady(int pid, long now);          // New / unblocked / demoted process joins its queue
    int  pickNext(long now);                   // removes and returns next PID (-1 if none); marks Running
    bool shouldPreempt(int runningPid) const;  // true if a higher queue has a waiting process
    void preempted(int pid, long now);         // running process kicked out; goes to FRONT of its queue
    void quantumExpired(int pid, long now);    // demote one level, goes to BACK of next queue
    void ageAndBoost(long now);                // aging + periodic priority boost
    void remove(int pid);                      // take a PID out of every queue (termination)
    void reset();

    int  quantumFor(int level) const;
    std::vector<int> queueContents(int level) const;
    int  queueSize(int level) const;
    int  readyCount() const;

    int demotionCount() const { return demotions_; }
    int agingCount() const { return agingPromotions_; }
    int boostCount() const { return boosts_; }
    int preemptionCount() const { return preemptions_; }

private:
    ProcessManager& pm_;
    EventLog& log_;
    std::deque<int> queues_[NUM_QUEUES];
    int demotions_ = 0, agingPromotions_ = 0, boosts_ = 0, preemptions_ = 0;
};

}  // namespace artpm

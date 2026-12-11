// SynchronizationManager.h - guards the ONE shared telemetry channel (MEMBER 1)
//
// DEADLOCK PREVENTION POLICY (strict lock ordering):
//  Rule 1. Resources are always acquired in the same global order:
//          (1) channel semaphore  ->  (2) buffer semaphore  ->  (3) stateMutex_ (short, leaf)
//          and released in the reverse order. No circular wait is possible.
//  Rule 2. stateMutex_ is NEVER held while waiting on a semaphore (no hold-and-wait).
//  Rule 3. stateMutex_ is only held for a few lines of bookkeeping, nothing blocking inside.
//  Rule 4. Only the current owner can release the channel.
#pragma once
#include <atomic>
#include <chrono>
#include <mutex>
#include <semaphore>
#include <vector>
#include "EventLog.h"

namespace artpm {

class SynchronizationManager {
public:
    explicit SynchronizationManager(EventLog& log);

    void acquire(int pid, long tick);          // blocks until the channel is free
    bool release(int pid, long tick);          // false if pid is not the owner

    int  owner() const;                        // -1 = free
    std::vector<int> waitingList() const;
    int  waitingCount() const;
    int  semaphoreAvailable() const;           // 1 = free, 0 = busy
    bool mutexLocked() const;                  // true while some thread owns the channel
    long acquisitions() const { return acquisitions_; }
    long violations() const { return violations_; }   // must always stay 0
    long busyMicros() const;

private:
    EventLog& log_;
    mutable std::mutex stateMutex_;            // protects owner_, waiting_, counters
    std::counting_semaphore<1> channel_{1};    // resource 1: the I/O channel (1 permit)
    std::counting_semaphore<1> buffer_{1};     // resource 2: the packet buffer (1 permit)
    int owner_ = -1;
    std::vector<int> waiting_;
    long acquisitions_ = 0;
    long busyMicros_ = 0;
    std::chrono::steady_clock::time_point acquiredAt_;
    std::atomic<int> inside_{0};               // threads currently inside the critical section
    std::atomic<long> violations_{0};          // times two threads were inside together
};

}  // namespace artpm

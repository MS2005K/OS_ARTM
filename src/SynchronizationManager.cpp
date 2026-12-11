#include "SynchronizationManager.h"
#include <algorithm>

namespace artpm {

SynchronizationManager::SynchronizationManager(EventLog& log) : log_(log) {}

void SynchronizationManager::acquire(int pid, long tick) {
    {
        std::lock_guard<std::mutex> lock(stateMutex_);    // short bookkeeping only
        waiting_.push_back(pid);
    }
    log_.add(tick, "SYNC", "CH_WAIT", pid, "requested the telemetry channel");

    channel_.acquire();      // resource 1 (blocks here, no mutex held)
    buffer_.acquire();       // resource 2 (always after resource 1)

    if (inside_.fetch_add(1) != 0) ++violations_;         // would mean a race condition
    {
        std::lock_guard<std::mutex> lock(stateMutex_);
        waiting_.erase(std::remove(waiting_.begin(), waiting_.end(), pid), waiting_.end());
        owner_ = pid;
        acquiredAt_ = std::chrono::steady_clock::now();
        ++acquisitions_;
    }
    log_.add(tick, "SYNC", "CH_ACQUIRE", pid, "channel and buffer acquired");
}

bool SynchronizationManager::release(int pid, long tick) {
    bool isOwner = false;
    {
        std::lock_guard<std::mutex> lock(stateMutex_);
        if (owner_ == pid) {
            isOwner = true;
            busyMicros_ += std::chrono::duration_cast<std::chrono::microseconds>(
                               std::chrono::steady_clock::now() - acquiredAt_).count();
            owner_ = -1;
        }
    }
    if (!isOwner) {
        log_.add(tick, "SYNC", "CH_RELEASE_DENIED", pid, "release refused: not the owner");
        return false;
    }
    inside_.fetch_sub(1);
    log_.add(tick, "SYNC", "CH_RELEASE", pid, "channel released");  // logged BEFORE the next owner can start
    buffer_.release();       // reverse order of acquisition
    channel_.release();
    return true;
}

int SynchronizationManager::owner() const {
    std::lock_guard<std::mutex> lock(stateMutex_);
    return owner_;
}
std::vector<int> SynchronizationManager::waitingList() const {
    std::lock_guard<std::mutex> lock(stateMutex_);
    return waiting_;
}
int SynchronizationManager::waitingCount() const {
    std::lock_guard<std::mutex> lock(stateMutex_);
    return static_cast<int>(waiting_.size());
}
int SynchronizationManager::semaphoreAvailable() const { return owner() == -1 ? 1 : 0; }
bool SynchronizationManager::mutexLocked() const { return owner() != -1; }
long SynchronizationManager::busyMicros() const {
    std::lock_guard<std::mutex> lock(stateMutex_);
    return busyMicros_;
}

}  // namespace artpm

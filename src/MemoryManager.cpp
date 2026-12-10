#include "MemoryManager.h"

namespace artpm {

static const size_t HISTORY_LIMIT = 200;
static const size_t WINDOW_SIZE = 50;

MemoryManager::MemoryManager(EventLog& log, int totalFrames)
    : log_(log), totalFrames_(totalFrames), frames_(totalFrames) {
    for (int i = totalFrames - 1; i >= 0; --i) freeFrames_.push_back(i);  // frame 0 is taken first
}

bool MemoryManager::createAddressSpace(int pid, int numPages) {
    if (numPages < 1 || tables_.count(pid)) return false;
    tables_[pid] = PageTable(numPages);
    faultsByPid_[pid] = 0;
    return true;
}

void MemoryManager::freeAddressSpace(int pid) {
    auto it = tables_.find(pid);
    if (it == tables_.end()) return;
    for (int page = 0; page < it->second.size(); ++page) {
        int f = it->second.frameOf(page);
        if (f < 0) continue;
        auto pos = lruPos_.find(f);
        if (pos != lruPos_.end()) { lruList_.erase(pos->second); lruPos_.erase(pos); }
        frames_[f] = FrameInfo();
        freeFrames_.push_back(f);
    }
    tables_.erase(it);
}

bool MemoryManager::canAllocateFixed(int numPages) const {
    return numPages <= static_cast<int>(freeFrames_.size());
}

bool MemoryManager::allocateFixed(int pid, int numPages) {
    if (!canAllocateFixed(numPages) || !createAddressSpace(pid, numPages)) return false;
    for (int page = 0; page < numPages; ++page) {
        int f = takeFreeFrame();
        frames_[f] = FrameInfo{true, pid, page, true};
        tables_[pid].map(page, f);
    }
    log_.add(0, "MEM", "FIXED_ALLOC", pid, std::to_string(numPages) + " frames reserved");
    return true;
}

int MemoryManager::takeFreeFrame() {
    int f = freeFrames_.back();
    freeFrames_.pop_back();
    return f;
}

void MemoryManager::touchFrame(int frame) {
    auto pos = lruPos_.find(frame);
    if (pos != lruPos_.end()) lruList_.erase(pos->second);
    lruList_.push_front(frame);
    lruPos_[frame] = lruList_.begin();
}

// LRU replacement: the frame at the BACK of the list was used longest ago.
int MemoryManager::evictLruFrame(AccessResult& result) {
    if (lruList_.empty()) return -1;
    int victim = lruList_.back();
    lruList_.pop_back();
    lruPos_.erase(victim);
    result.victimPid = frames_[victim].pid;
    result.victimPage = frames_[victim].page;
    auto t = tables_.find(result.victimPid);
    if (t != tables_.end()) t->second.unmap(result.victimPage);   // victim page becomes invalid
    frames_[victim] = FrameInfo();
    return victim;
}

void MemoryManager::trackWindow(bool faulted) {
    window_.push_back(faulted);
    if (window_.size() > WINDOW_SIZE) window_.pop_front();
}

AccessResult MemoryManager::access(int pid, int page, long now) {
    AccessResult r;
    auto t = tables_.find(pid);
    if (t == tables_.end() || !t->second.inRange(page)) {
        log_.add(now, "MEM", "INVALID_ACCESS", pid, "page " + std::to_string(page) + " outside address space");
        return r;
    }
    PageTable& table = t->second;

    if (table.isValid(page)) {                                   // page HIT
        r.ok = r.hit = true;
        r.frame = table.frameOf(page);
        if (!frames_[r.frame].pinned) touchFrame(r.frame);
        ++hits_;
        trackWindow(false);
        log_.add(now, "MEM", "PAGE_HIT", pid, "page " + std::to_string(page) + " in frame " + std::to_string(r.frame));
        return r;
    }

    // page FAULT: bring the page in
    ++faults_;
    ++faultsByPid_[pid];
    trackWindow(true);
    int frame;
    if (!freeFrames_.empty()) {
        frame = takeFreeFrame();
    } else {
        frame = evictLruFrame(r);
        if (frame < 0) {
            log_.add(now, "MEM", "OUT_OF_MEMORY", pid, "no frame can be replaced");
            return r;
        }
        r.replaced = true;
        ++replacements_;
        ReplacementRecord rec{now, pid, page, r.victimPid, r.victimPage, frame};
        history_.push_back(rec);
        if (history_.size() > HISTORY_LIMIT) history_.pop_front();
        log_.add(now, "MEM", "PAGE_REPLACE", pid,
                 "LRU victim: pid " + std::to_string(r.victimPid) + " page " + std::to_string(r.victimPage) +
                 " (frame " + std::to_string(frame) + ")");
    }
    frames_[frame] = FrameInfo{true, pid, page, false};
    table.map(page, frame);
    touchFrame(frame);
    r.ok = true;
    r.frame = frame;
    log_.add(now, "MEM", "PAGE_FAULT", pid, "page " + std::to_string(page) + " loaded into frame " + std::to_string(frame));
    return r;
}

void MemoryManager::reset() {
    frames_.assign(totalFrames_, FrameInfo());
    freeFrames_.clear();
    for (int i = totalFrames_ - 1; i >= 0; --i) freeFrames_.push_back(i);
    tables_.clear(); faultsByPid_.clear();
    lruList_.clear(); lruPos_.clear();
    hits_ = faults_ = replacements_ = 0;
    history_.clear(); window_.clear();
}

double MemoryManager::utilizationPercent() const {
    return totalFrames_ == 0 ? 0.0 : 100.0 * usedFrames() / totalFrames_;
}
double MemoryManager::hitRatio() const {
    long total = hits_ + faults_;
    return total == 0 ? 0.0 : 100.0 * hits_ / total;
}
long MemoryManager::faultsOf(int pid) const {
    auto it = faultsByPid_.find(pid);
    return it == faultsByPid_.end() ? 0 : it->second;
}

// Thrashing control: RAM is full and more than 60% of the last 50 accesses faulted.
bool MemoryManager::isThrashing() const {
    if (window_.size() < WINDOW_SIZE || !freeFrames_.empty()) return false;
    int f = 0;
    for (bool b : window_) if (b) ++f;
    return f * 100 > 60 * static_cast<int>(window_.size());
}

const PageTable* MemoryManager::pageTable(int pid) const {
    auto it = tables_.find(pid);
    return it == tables_.end() ? nullptr : &it->second;
}

std::vector<int> MemoryManager::lruOrder(int maxCount) const {
    std::vector<int> out;
    for (int f : lruList_) {
        if (static_cast<int>(out.size()) >= maxCount) break;
        out.push_back(f);
    }
    return out;
}

}  // namespace artpm

// MemoryManager.h - demand paging + LRU replacement (MEMBER 2)
//
// No real RAM is used: frames are just entries in a table.
// Demand paging: a page is loaded only when the process touches it (page fault).
// LRU: when RAM is full, the Least Recently Used frame is replaced.
//
// Two modes (needed for the FCFS vs MLFQ comparison):
//  - demand paging : access()
//  - fixed memory  : allocateFixed() reserves ALL pages at start, no faults ever.
#pragma once
#include <deque>
#include <list>
#include <map>
#include <unordered_map>
#include <vector>
#include "Common.h"
#include "EventLog.h"
#include "PageTable.h"

namespace artpm {

struct AccessResult {
    bool ok = false;          // false = invalid page / out of memory
    bool hit = false;
    bool replaced = false;    // a victim page was thrown out
    int  frame = -1;
    int  victimPid = -1;
    int  victimPage = -1;
};

struct FrameInfo {
    bool used = false;
    int  pid = -1;
    int  page = -1;
    bool pinned = false;      // fixed allocation: never replaced
};

struct ReplacementRecord {
    long tick = 0;
    int  pid = 0, page = 0;               // page loaded
    int  victimPid = 0, victimPage = 0;   // page thrown out
    int  frame = 0;
};

class MemoryManager {
public:
    MemoryManager(EventLog& log, int totalFrames = TOTAL_FRAMES);

    bool createAddressSpace(int pid, int numPages);   // empty page table, nothing in RAM yet
    void freeAddressSpace(int pid);                   // release all frames of the process
    bool allocateFixed(int pid, int numPages);        // baseline: load every page now
    bool canAllocateFixed(int numPages) const;

    AccessResult access(int pid, int page, long now); // the heart of demand paging
    void reset();

    // statistics and views for GUI / analyzer
    int  totalFrames() const { return totalFrames_; }
    int  usedFrames() const { return totalFrames_ - static_cast<int>(freeFrames_.size()); }
    int  freeFrameCount() const { return static_cast<int>(freeFrames_.size()); }
    double utilizationPercent() const;
    long hits() const { return hits_; }
    long faults() const { return faults_; }
    long replacements() const { return replacements_; }
    double hitRatio() const;
    long faultsOf(int pid) const;
    bool isThrashing() const;                         // many faults in the recent window
    const PageTable* pageTable(int pid) const;
    const FrameInfo& frame(int index) const { return frames_[index]; }
    const std::deque<ReplacementRecord>& history() const { return history_; }
    std::vector<int> lruOrder(int maxCount) const;    // frames, most recent first

private:
    int  takeFreeFrame();
    int  evictLruFrame(AccessResult& result);
    void touchFrame(int frame);
    void trackWindow(bool faulted);

    EventLog& log_;
    int totalFrames_;
    std::vector<FrameInfo> frames_;
    std::vector<int> freeFrames_;
    std::map<int, PageTable> tables_;
    std::map<int, long> faultsByPid_;

    // LRU bookkeeping: front = most recently used, back = least recently used
    std::list<int> lruList_;
    std::unordered_map<int, std::list<int>::iterator> lruPos_;

    long hits_ = 0, faults_ = 0, replacements_ = 0;
    std::deque<ReplacementRecord> history_;   // last 200 replacements
    std::deque<bool> window_;                 // last 50 accesses (true = fault)
};

}  // namespace artpm

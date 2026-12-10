// test_memory.cpp - Member 2 tests: demand paging, page faults, LRU
#include "../src/MemoryManager.h"
#include "TestHelper.h"
using namespace artpm;

int main() {
    EventLog log;
    MemoryManager mem(log, 3);                       // tiny RAM: 3 frames, easy to follow

    CHECK("address space created", mem.createAddressSpace(1, 10));
    CHECK("duplicate address space refused", !mem.createAddressSpace(1, 5));
    CHECK("no page is in RAM at start (demand paging)", mem.pageTable(1)->validCount() == 0);

    AccessResult r = mem.access(1, 0, 1);
    CHECK("first touch is a page fault", r.ok && !r.hit);
    CHECK("faulted page becomes valid", mem.pageTable(1)->isValid(0));
    r = mem.access(1, 0, 2);
    CHECK("second touch is a page hit", r.ok && r.hit);
    CHECK("fault + hit counters", mem.faults() == 1 && mem.hits() == 1);
    CHECK("hit ratio 50%", mem.hitRatio() == 50.0);

    mem.access(1, 1, 3); mem.access(1, 2, 4);        // RAM now full: pages 0,1,2
    CHECK("RAM full, 100% utilization", mem.utilizationPercent() == 100.0);
    mem.access(1, 0, 5);                             // page 0 is now most recent; page 1 is LRU
    r = mem.access(1, 3, 6);                         // must evict page 1
    CHECK("full RAM causes replacement", r.ok && r.replaced);
    CHECK("LRU victim is page 1", r.victimPid == 1 && r.victimPage == 1);
    CHECK("victim page is now invalid", !mem.pageTable(1)->isValid(1));
    CHECK("recently used page 0 survived", mem.pageTable(1)->isValid(0));
    CHECK("replacement counted + history kept", mem.replacements() == 1 && mem.history().size() == 1);

    r = mem.access(1, 99, 7);
    CHECK("invalid page access rejected", !r.ok);
    r = mem.access(42, 0, 7);
    CHECK("unknown process access rejected", !r.ok);

    mem.freeAddressSpace(1);
    CHECK("deallocation frees all frames", mem.freeFrameCount() == 3 && mem.usedFrames() == 0);
    CHECK("page table removed", mem.pageTable(1) == nullptr);

    // two processes compete
    mem.createAddressSpace(2, 5); mem.createAddressSpace(3, 5);
    mem.access(2, 0, 10); mem.access(2, 1, 11); mem.access(3, 0, 12);
    r = mem.access(3, 1, 13);
    CHECK("cross-process replacement picks global LRU (pid 2 page 0)", r.replaced && r.victimPid == 2 && r.victimPage == 0);
    CHECK("per-process fault count", mem.faultsOf(2) == 2 && mem.faultsOf(3) == 2);
    CHECK("each frame maps one page (frame table consistent)", mem.frame(r.frame).pid == 3 && mem.frame(r.frame).page == 1);

    // fixed allocation baseline
    EventLog log2; MemoryManager fixed(log2, 10);
    CHECK("fixed allocation succeeds when frames are free", fixed.allocateFixed(1, 6));
    CHECK("fixed allocation fails when RAM is too small", !fixed.canAllocateFixed(6) && !fixed.allocateFixed(2, 6));
    AccessResult fr = fixed.access(1, 5, 1);
    CHECK("fixed-memory process never faults", fr.hit && fixed.faults() == 0);

    // thrashing: 3 frames, cycle through 4 pages -> every access faults with LRU
    EventLog log3; MemoryManager th(log3, 3);
    th.createAddressSpace(1, 4);
    for (int i = 0; i < 60; ++i) th.access(1, i % 4, i);
    CHECK("thrashing detected on cyclic overload", th.isThrashing());
    CHECK("default RAM is 128 MB / 4 KB = 32768 frames", TOTAL_FRAMES == 32768);
    return TEST_SUMMARY();
}

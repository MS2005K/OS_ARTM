// test_controller.cpp - tests the GUI-facing controller (no Qt needed): real backend, real threads.
#include <chrono>
#include <cstdlib>
#include <cstdio>
#include <thread>
#include "../src/gui/SimController.h"
using namespace artpm;
static int passed = 0, failed = 0;
#define CHECK(c) do { if (c) ++passed; else { ++failed; std::printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)
static void sleepMs(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
static bool waitFinished(SimController& c, int ms) {
    for (int i = 0; i < ms / 10; ++i) { if (c.state() == RunState::Finished) return true; sleepMs(10); }
    return false;
}
int main() {
    { // drone run to completion matches the terminal backend result
        SimController c; std::string err;
        CHECK(c.state() == RunState::Idle);
        CHECK(c.start(WorkloadKind::Drone, SchedulingMode::MLFQ_PAGING, 300, &err));
        sleepMs(150);
        Snapshot mid = c.snapshot();
        CHECK(mid.tick > 0 && mid.total == 14);
        CHECK(waitFinished(c, 20000));
        Snapshot s = c.snapshot();
        CHECK(s.state == RunState::Finished && s.completed == 14);
        Simulator ref(SchedulingMode::MLFQ_PAGING, 300); ref.loadWorkload(droneWorkload()); ref.run();
        Metrics m = PerformanceAnalyzer::compute(ref.log(), ref.processes(), ref.totalTicks(), ref.peakMemoryUtilization());
        CHECK(std::abs(s.tick - ref.totalTicks()) < ref.totalTicks() / 5);   // real telemetry threads: small timing jitter
        CHECK(s.metrics.pageFaults == m.pageFaults);
        CHECK(std::abs(s.metrics.contextSwitches - m.contextSwitches) < m.contextSwitches / 5 + 5);
        CHECK(s.procs.size() == 14 && s.memBlocks.size() == 128);
        CHECK(s.violations == 0);
        CHECK(c.reset() && c.state() == RunState::Idle);
        Snapshot z = c.snapshot();
        CHECK(z.total == 0 && z.tick == 0 && z.faults == 0 && z.usedFrames == 0);
    }
    { // pause / resume / reset while running
        SimController c; std::string err;
        CHECK(!c.pause());
        CHECK(c.start(WorkloadKind::Drone, SchedulingMode::MLFQ_PAGING, 2000, &err));
        sleepMs(100);
        CHECK(c.pause());
        sleepMs(60);
        long t1 = c.snapshot().tick; sleepMs(150); long t2 = c.snapshot().tick;
        CHECK(t1 == t2 && t1 > 0);
        CHECK(c.state() == RunState::Paused);
        CHECK(c.resume()); sleepMs(150);
        CHECK(c.snapshot().tick > t2);
        CHECK(c.reset());
        CHECK(c.snapshot().total == 0);
        CHECK(c.start(WorkloadKind::Mixed, SchedulingMode::FCFS_FIXED, 300, &err));   // restart after reset
        CHECK(waitFinished(c, 20000));
        CHECK(c.snapshot().completed == c.snapshot().total);
    }
    { // custom workload and validation
        SimController c; std::string err;
        CHECK(!c.start(WorkloadKind::Custom, SchedulingMode::MLFQ_PAGING, 300, &err) && !err.empty());
        ProcessSpec bad; bad.name = ""; CHECK(!c.addCustomProcess(bad, &err));
        bad.name = "x"; bad.burstTime = 0; CHECK(!c.addCustomProcess(bad, &err));
        ProcessSpec ok; ok.name = "Custom-1"; ok.type = ProcessType::Navigation; ok.burstTime = 8; ok.numPages = 50;
        CHECK(c.addCustomProcess(ok, &err) && c.customCount() == 1);
        CHECK(c.start(WorkloadKind::Custom, SchedulingMode::MLFQ_PAGING, 2000, &err));
        CHECK(waitFinished(c, 20000));
        Snapshot s = c.snapshot();
        CHECK(s.total == 1 && s.completed == 1);
    }
    { // FCFS vs MLFQ comparison on the real backend
        SimController c; std::string err;
        CHECK(c.runComparison(WorkloadKind::Drone, &err));
        for (int i = 0; i < 1500 && c.comparison().running; ++i) sleepMs(10);
        Comparison cm = c.comparison();
        CHECK(cm.available && cm.fcfs.finished == 14 && cm.mlfq.finished == 14);
        CHECK(cm.mlfq.avgResponse < cm.fcfs.avgResponse);
    }
    std::printf("%d/%d tests passed\n", passed, passed + failed);
    return failed ? 1 : 0;
}

// test_performance.cpp - Member 3 tests: analyzer formulas, end-to-end FCFS vs MLFQ, CSV
#include <cstdio>
#include <fstream>
#include <string>
#include "../src/PerformanceAnalyzer.h"
#include "../src/Simulator.h"
#include "../src/Workloads.h"
#include "TestHelper.h"
using namespace artpm;

static bool near(double a, double b) { return a - b < 0.0001 && b - a < 0.0001; }

int main() {
    // ---- 1. exact formula check with hand-made data ----
    EventLog log; ProcessManager pm(log);
    ProcessSpec s; s.name = "A"; s.burstTime = 4; int a = pm.createProcess(s);
    s.name = "B"; s.burstTime = 3; s.arrivalTime = 2; int b = pm.createProcess(s);
    PCB* pa = pm.find(a); PCB* pb = pm.find(b);
    pa->firstRunTime = 0; pa->finishTime = 10; pa->blockedTime = 2; pa->state = ProcessState::Terminated;
    pb->firstRunTime = 5; pb->finishTime = 12; pb->blockedTime = 0; pb->state = ProcessState::Terminated;
    for (int i = 0; i < 7; ++i) log.add(i, "CPU", "CPU_BUSY", a, "");
    log.add(7, "CPU", "CPU_OVERHEAD", a, ""); log.add(8, "CPU", "CPU_IDLE", -1, ""); log.add(9, "CPU", "CPU_IDLE", -1, "");
    for (int i = 0; i < 3; ++i) log.add(i, "SCHED", "CONTEXT_SWITCH", a, "");
    for (int i = 0; i < 6; ++i) log.add(i, "MEM", "PAGE_HIT", a, "");
    for (int i = 0; i < 2; ++i) log.add(i, "MEM", "PAGE_FAULT", a, "");
    log.add(1, "MEM", "PAGE_REPLACE", a, "");
    Metrics m = PerformanceAnalyzer::compute(log, pm, 10, 55.5);
    CHECK("avg waiting = (4+7)/2 = 5.5", near(m.avgWaiting, 5.5));
    CHECK("avg response = (0+3)/2 = 1.5", near(m.avgResponse, 1.5));
    CHECK("avg turnaround = (10+10)/2 = 10", near(m.avgTurnaround, 10.0));
    CHECK("CPU utilization = 7/10 = 70%", near(m.cpuUtilization, 70.0));
    CHECK("throughput = 2 per 10 ticks = 200", near(m.throughput, 200.0));
    CHECK("context switches counted from log", m.contextSwitches == 3);
    CHECK("context-switch overhead = 10%", near(m.contextSwitchOverhead, 10.0));
    CHECK("page hit ratio = 6/8 = 75%", near(m.pageHitRatio, 75.0));
    CHECK("faults and replacements counted", m.pageFaults == 2 && m.replacements == 1);
    CHECK("peak memory utilization passed through", near(m.peakMemoryUtilization, 55.5));

    // ---- 2. end-to-end: same workload, two schedulers ----
    Simulator fcfs(SchedulingMode::FCFS_FIXED, 100);
    Simulator mlfq(SchedulingMode::MLFQ_PAGING, 100);
    CHECK("workload accepted", fcfs.loadWorkload(smallWorkload()) == 5 && mlfq.loadWorkload(smallWorkload()) == 5);
    fcfs.run(); mlfq.run();
    CHECK("FCFS finished every process", fcfs.processes().allFinished());
    CHECK("MLFQ finished every process", mlfq.processes().allFinished());
    CHECK("all frames freed at the end (deallocation)", fcfs.memory().usedFrames() == 0 && mlfq.memory().usedFrames() == 0);
    Metrics f = PerformanceAnalyzer::compute(fcfs.log(), fcfs.processes(), fcfs.totalTicks(), fcfs.peakMemoryUtilization());
    Metrics q = PerformanceAnalyzer::compute(mlfq.log(), mlfq.processes(), mlfq.totalTicks(), mlfq.peakMemoryUtilization());
    CHECK("FCFS has no page faults (fixed memory)", f.pageFaults == 0);
    CHECK("MLFQ has page faults (demand paging)", q.pageFaults > 0 && q.pageHits > 0);
    CHECK("MLFQ preempts, FCFS never does", q.preemptions > 0 && f.preemptions == 0);
    CHECK("flight response better with MLFQ", q.flightAvgResponse < f.flightAvgResponse);
    CHECK("busy+overhead+idle ticks equal total ticks",
          mlfq.log().countKind("CPU_BUSY") + mlfq.log().countKind("CPU_OVERHEAD") + mlfq.log().countKind("CPU_IDLE") == mlfq.totalTicks());
    CHECK("busy ticks equal total burst time", mlfq.log().countKind("CPU_BUSY") == 30 + 30 + 10 + 6 + 6);
    CHECK("telemetry channel was used", q.telemetryUtilization > 0 && mlfq.telemetry().sync().violations() == 0);
    CHECK("every telemetry thread ended", mlfq.telemetry().pendingRequests() == 0);

    // ---- 3. full drone workload: no starvation, MLFQ keeps flight latency low ----
    Simulator bigF(SchedulingMode::FCFS_FIXED, 50), bigQ(SchedulingMode::MLFQ_PAGING, 50);
    bigF.loadWorkload(droneWorkload()); bigQ.loadWorkload(droneWorkload());
    bigF.run(); bigQ.run();
    Metrics bf = PerformanceAnalyzer::compute(bigF.log(), bigF.processes(), bigF.totalTicks(), bigF.peakMemoryUtilization());
    Metrics bq = PerformanceAnalyzer::compute(bigQ.log(), bigQ.processes(), bigQ.totalTicks(), bigQ.peakMemoryUtilization());
    CHECK("drone workload: all 14 finish under MLFQ (no starvation)", bq.finished == 14 && bf.finished == 14);
    CHECK("drone workload: LRU replacement happens under memory pressure", bq.replacements > 0);
    CHECK("drone workload: flight response under 1 ms (10 ticks) with MLFQ", bq.flightMaxResponse * SIM_TICK_MICROS < 1000.0);
    CHECK("drone workload: MLFQ flight response beats FCFS", bq.flightAvgResponse < bf.flightAvgResponse);

    // ---- 4. CSV output ----
    bool ok = PerformanceAnalyzer::writeComparisonCsv("/tmp/artpm_cmp.csv", bf, bq)
           && PerformanceAnalyzer::writeProcessCsv("/tmp/artpm_proc.csv", bigQ.processes())
           && bigQ.log().saveCsv("/tmp/artpm_log.csv");
    std::ifstream in("/tmp/artpm_cmp.csv"); std::string header; std::getline(in, header);
    CHECK("CSV files written", ok && header == "metric,FCFS_FixedMemory,MLFQ_DemandPaging");
    return TEST_SUMMARY();
}

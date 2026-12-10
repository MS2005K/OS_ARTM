// main.cpp - terminal demo: runs FCFS vs MLFQ on the drone workload and prints the comparison
#include <cstdio>
#include <string>
#include <sys/stat.h>
#include "PerformanceAnalyzer.h"
#include "Simulator.h"
#include "Workloads.h"

using namespace artpm;

static Metrics runMode(SchedulingMode mode, const std::string& name, const std::string& dir, int wallMicros) {
    Simulator sim(mode, wallMicros);
    sim.loadWorkload(droneWorkload());
    sim.run();
    Metrics m = PerformanceAnalyzer::compute(sim.log(), sim.processes(), sim.totalTicks(),
                                             sim.peakMemoryUtilization());
    PerformanceAnalyzer::writeProcessCsv(dir + "/processes_" + name + ".csv", sim.processes());
    sim.log().saveCsv(dir + "/event_log_" + name + ".csv");
    if (sim.memory().isThrashing()) std::printf("  note: memory was thrashing at the end of %s\n", name.c_str());
    return m;
}

static void row(const char* name, double a, double b) {
    std::printf("%-38s %14.2f %14.2f\n", name, a, b);
}

int main(int argc, char** argv) {
    std::string dir = argc > 1 ? argv[1] : "reports";
    int wallMicros = argc > 2 ? std::stoi(argv[2]) : 300;     // real microseconds per tick
    mkdir(dir.c_str(), 0755);

    std::printf("ART-PM simulator: running FCFS + fixed memory ...\n");
    Metrics fcfs = runMode(SchedulingMode::FCFS_FIXED, "fcfs", dir, wallMicros);
    std::printf("ART-PM simulator: running MLFQ + demand paging + LRU ...\n");
    Metrics mlfq = runMode(SchedulingMode::MLFQ_PAGING, "mlfq", dir, wallMicros);

    std::printf("\n%-38s %14s %14s\n", "Metric (1 tick = 100 us)", "FCFS+Fixed", "MLFQ+Paging");
    std::printf("--------------------------------------------------------------------\n");
    row("Processes finished", fcfs.finished, mlfq.finished);
    row("Total ticks", fcfs.totalTicks, mlfq.totalTicks);
    row("Avg waiting time (ticks)", fcfs.avgWaiting, mlfq.avgWaiting);
    row("Avg response time (ticks)", fcfs.avgResponse, mlfq.avgResponse);
    row("Avg turnaround time (ticks)", fcfs.avgTurnaround, mlfq.avgTurnaround);
    row("Flight avg response (ticks)", fcfs.flightAvgResponse, mlfq.flightAvgResponse);
    row("Flight avg response (ms)", fcfs.flightAvgResponse * SIM_TICK_MICROS / 1000, mlfq.flightAvgResponse * SIM_TICK_MICROS / 1000);
    row("Image max waiting (ticks, starvation)", fcfs.imageMaxWaiting, mlfq.imageMaxWaiting);
    row("CPU utilization (%)", fcfs.cpuUtilization, mlfq.cpuUtilization);
    row("Throughput (proc / 1000 ticks)", fcfs.throughput, mlfq.throughput);
    row("Context switches", fcfs.contextSwitches, mlfq.contextSwitches);
    row("Context-switch overhead (%)", fcfs.contextSwitchOverhead, mlfq.contextSwitchOverhead);
    row("Page faults", fcfs.pageFaults, mlfq.pageFaults);
    row("Page hit ratio (%)", fcfs.pageHitRatio, mlfq.pageHitRatio);
    row("Page replacements (LRU)", fcfs.replacements, mlfq.replacements);
    row("Peak memory utilization (%)", fcfs.peakMemoryUtilization, mlfq.peakMemoryUtilization);
    row("Telemetry channel utilization (%)", fcfs.telemetryUtilization, mlfq.telemetryUtilization);
    row("Preemptions", fcfs.preemptions, mlfq.preemptions);
    row("Demotions / boosts / aging", mlfq.demotions, mlfq.boosts + mlfq.agingPromotions);

    PerformanceAnalyzer::writeComparisonCsv(dir + "/performance_comparison.csv", fcfs, mlfq);
    std::printf("\nCSV reports written to %s/ (performance_comparison.csv, processes_*.csv, event_log_*.csv)\n", dir.c_str());
    return 0;
}

// PerformanceAnalyzer.h - turns the event log + PCBs into real numbers (MEMBER 3)
// One tick = 100 microseconds of simulated time (SIM_TICK_MICROS).
#pragma once
#include <string>
#include "EventLog.h"
#include "ProcessManager.h"

namespace artpm {

const double SIM_TICK_MICROS = 100.0;

struct Metrics {
    int    processes = 0, finished = 0;
    long   totalTicks = 0;
    double avgWaiting = 0, avgResponse = 0, avgTurnaround = 0;       // in ticks
    double cpuUtilization = 0;                                      // %
    double throughput = 0;                                          // processes per 1000 ticks
    long   contextSwitches = 0;
    double contextSwitchOverhead = 0;                               // % of all ticks
    long   pageFaults = 0, pageHits = 0, replacements = 0;
    double pageHitRatio = 0;                                        // %
    double faultRatePer1000 = 0;                                    // faults per 1000 ticks
    double peakMemoryUtilization = 0;                               // %
    double telemetryUtilization = 0;                                // %
    long   preemptions = 0, demotions = 0, boosts = 0, agingPromotions = 0;
    double flightAvgResponse = 0, flightMaxResponse = 0;            // ticks
    double flightAvgWaiting = 0, imageAvgWaiting = 0, imageMaxWaiting = 0;
};

class PerformanceAnalyzer {
public:
    static Metrics compute(const EventLog& log, const ProcessManager& pm,
                           long totalTicks, double peakMemoryUtilization);
    static bool writeComparisonCsv(const std::string& path, const Metrics& fcfs, const Metrics& mlfq);
    static bool writeProcessCsv(const std::string& path, const ProcessManager& pm);
    static int  waitingTime(const PCB& p);   // turnaround - burst - blocked
};

}  // namespace artpm

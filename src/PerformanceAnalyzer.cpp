#include "PerformanceAnalyzer.h"
#include <algorithm>
#include <fstream>

namespace artpm {

int PerformanceAnalyzer::waitingTime(const PCB& p) {
    // time not executing and not blocked on I/O or a page fault
    return (p.finishTime - p.arrivalTime) - p.burstTime - p.blockedTime;
}

Metrics PerformanceAnalyzer::compute(const EventLog& log, const ProcessManager& pm,
                                     long totalTicks, double peakMemoryUtilization) {
    Metrics m;
    m.totalTicks = totalTicks;
    m.peakMemoryUtilization = peakMemoryUtilization;

    // ---- counts taken from the event log ----
    long busy = 0, overhead = 0;
    long acquireMicros = -1, channelBusy = 0;
    std::vector<LogEvent> events = log.snapshot();
    for (const LogEvent& e : events) {
        if (e.kind == "CPU_BUSY") ++busy;
        else if (e.kind == "CPU_OVERHEAD") ++overhead;
        else if (e.kind == "CONTEXT_SWITCH") ++m.contextSwitches;
        else if (e.kind == "PAGE_FAULT") ++m.pageFaults;
        else if (e.kind == "PAGE_HIT") ++m.pageHits;
        else if (e.kind == "PAGE_REPLACE") ++m.replacements;
        else if (e.kind == "PREEMPT") ++m.preemptions;
        else if (e.kind == "DEMOTE") ++m.demotions;
        else if (e.kind == "BOOST") ++m.boosts;
        else if (e.kind == "AGING") ++m.agingPromotions;
        else if (e.kind == "CH_ACQUIRE") acquireMicros = e.wallMicros;
        else if (e.kind == "CH_RELEASE" && acquireMicros >= 0) {
            channelBusy += e.wallMicros - acquireMicros;
            acquireMicros = -1;
        }
    }
    if (totalTicks > 0) {
        m.cpuUtilization = 100.0 * busy / totalTicks;
        m.contextSwitchOverhead = 100.0 * overhead / totalTicks;
        m.faultRatePer1000 = 1000.0 * m.pageFaults / totalTicks;
    }
    long accesses = m.pageFaults + m.pageHits;
    m.pageHitRatio = accesses == 0 ? 0.0 : 100.0 * m.pageHits / accesses;
    if (!events.empty()) {
        long span = events.back().wallMicros - events.front().wallMicros;
        if (span > 0) m.telemetryUtilization = 100.0 * channelBusy / span;
    }

    // ---- per-process metrics from the PCBs ----
    double sumWait = 0, sumResp = 0, sumTurn = 0;
    double fSumResp = 0, fSumWait = 0, iSumWait = 0;
    int fCount = 0, iCount = 0;
    for (int pid : pm.allPids()) {
        const PCB* p = pm.find(pid);
        ++m.processes;
        if (p->state != ProcessState::Terminated || p->finishTime < 0 || p->firstRunTime < 0) continue;
        ++m.finished;
        int wait = waitingTime(*p);
        int resp = p->firstRunTime - p->arrivalTime;
        sumWait += wait;
        sumResp += resp;
        sumTurn += p->finishTime - p->arrivalTime;
        if (p->type == ProcessType::FlightControl) {
            ++fCount; fSumResp += resp; fSumWait += wait;
            m.flightMaxResponse = std::max<double>(m.flightMaxResponse, resp);
        }
        if (p->type == ProcessType::ImageProcessing) {
            ++iCount; iSumWait += wait;
            m.imageMaxWaiting = std::max<double>(m.imageMaxWaiting, wait);
        }
    }
    if (m.finished > 0) {
        m.avgWaiting = sumWait / m.finished;
        m.avgResponse = sumResp / m.finished;
        m.avgTurnaround = sumTurn / m.finished;
        if (totalTicks > 0) m.throughput = 1000.0 * m.finished / totalTicks;
    }
    if (fCount > 0) { m.flightAvgResponse = fSumResp / fCount; m.flightAvgWaiting = fSumWait / fCount; }
    if (iCount > 0) m.imageAvgWaiting = iSumWait / iCount;
    return m;
}

bool PerformanceAnalyzer::writeComparisonCsv(const std::string& path, const Metrics& a, const Metrics& b) {
    std::ofstream out(path);
    if (!out) return false;
    out << "metric,FCFS_FixedMemory,MLFQ_DemandPaging\n";
    auto row = [&out](const std::string& name, double x, double y) {
        out << name << ',' << x << ',' << y << '\n';
    };
    row("processes_finished", a.finished, b.finished);
    row("total_ticks", a.totalTicks, b.totalTicks);
    row("avg_waiting_ticks", a.avgWaiting, b.avgWaiting);
    row("avg_response_ticks", a.avgResponse, b.avgResponse);
    row("avg_turnaround_ticks", a.avgTurnaround, b.avgTurnaround);
    row("flight_avg_response_ticks", a.flightAvgResponse, b.flightAvgResponse);
    row("flight_max_response_ticks", a.flightMaxResponse, b.flightMaxResponse);
    row("image_max_waiting_ticks", a.imageMaxWaiting, b.imageMaxWaiting);
    row("cpu_utilization_percent", a.cpuUtilization, b.cpuUtilization);
    row("throughput_per_1000_ticks", a.throughput, b.throughput);
    row("context_switches", a.contextSwitches, b.contextSwitches);
    row("context_switch_overhead_percent", a.contextSwitchOverhead, b.contextSwitchOverhead);
    row("page_faults", a.pageFaults, b.pageFaults);
    row("page_hits", a.pageHits, b.pageHits);
    row("page_hit_ratio_percent", a.pageHitRatio, b.pageHitRatio);
    row("page_faults_per_1000_ticks", a.faultRatePer1000, b.faultRatePer1000);
    row("page_replacements", a.replacements, b.replacements);
    row("peak_memory_utilization_percent", a.peakMemoryUtilization, b.peakMemoryUtilization);
    row("telemetry_channel_utilization_percent", a.telemetryUtilization, b.telemetryUtilization);
    row("preemptions", a.preemptions, b.preemptions);
    row("demotions", a.demotions, b.demotions);
    row("priority_boosts", a.boosts, b.boosts);
    row("aging_promotions", a.agingPromotions, b.agingPromotions);
    return true;
}

bool PerformanceAnalyzer::writeProcessCsv(const std::string& path, const ProcessManager& pm) {
    std::ofstream out(path);
    if (!out) return false;
    out << "pid,name,type,arrival,burst,first_run,finish,response,waiting,turnaround,blocked,page_faults\n";
    for (int pid : pm.allPids()) {
        const PCB* p = pm.find(pid);
        bool done = p->state == ProcessState::Terminated && p->finishTime >= 0 && p->firstRunTime >= 0;
        out << p->pid << ',' << p->name << ',' << toString(p->type) << ',' << p->arrivalTime << ','
            << p->burstTime << ',' << p->firstRunTime << ',' << p->finishTime << ','
            << (done ? p->firstRunTime - p->arrivalTime : -1) << ','
            << (done ? waitingTime(*p) : -1) << ','
            << (done ? p->finishTime - p->arrivalTime : -1) << ','
            << p->blockedTime << ',' << p->pageFaults << '\n';
    }
    return true;
}

}  // namespace artpm

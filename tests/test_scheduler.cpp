// test_scheduler.cpp - Member 1 tests: process creation + MLFQ
#include "../src/MLFQScheduler.h"
#include "TestHelper.h"
using namespace artpm;

static ProcessSpec spec(const std::string& n, ProcessType t, int burst) {
    ProcessSpec s; s.name = n; s.type = t; s.burstTime = burst; return s;
}

int main() {
    EventLog log; ProcessManager pm(log); MLFQScheduler mlfq(pm, log);

    int a = pm.createProcess(spec("flight", ProcessType::FlightControl, 6));
    int b = pm.createProcess(spec("nav", ProcessType::Navigation, 6));
    int c = pm.createProcess(spec("image", ProcessType::ImageProcessing, 6));
    CHECK("process creation gives PIDs", a > 0 && b > 0 && c > 0);
    CHECK("PIDs are unique", a != b && b != c && a != c);
    CHECK("invalid burst rejected", pm.createProcess(spec("bad", ProcessType::Navigation, 0)) == -1);
    CHECK("empty name rejected", pm.createProcess(spec("", ProcessType::Navigation, 3)) == -1);
    CHECK("new process starts in New", pm.find(a)->state == ProcessState::New);
    CHECK("types map to queues 0/1/2", pm.find(a)->currentQueue == 0 && pm.find(b)->currentQueue == 1 && pm.find(c)->currentQueue == 2);

    CHECK("New->Running is illegal", !pm.changeState(a, ProcessState::Running, 0));
    mlfq.addReady(c, 0); mlfq.addReady(b, 0); mlfq.addReady(a, 0);
    CHECK("state is Ready after enqueue", pm.find(a)->state == ProcessState::Ready);
    CHECK("queue sizes 1/1/1", mlfq.queueSize(0) == 1 && mlfq.queueSize(1) == 1 && mlfq.queueSize(2) == 1);

    int first = mlfq.pickNext(1);
    CHECK("highest queue is served first", first == a);
    CHECK("picked process is Running", pm.find(a)->state == ProcessState::Running);
    CHECK("response time = first run - arrival", pm.responseTime(a) == 1);

    mlfq.quantumExpired(a, 3);
    CHECK("quantum expiry demotes Q0 -> Q1", pm.find(a)->currentQueue == 1);

    // fresh scheduler for the remaining checks
    EventLog log2; ProcessManager pm2(log2); MLFQScheduler s(pm2, log2);
    int low = pm2.createProcess(spec("image", ProcessType::ImageProcessing, 20));
    int hi  = pm2.createProcess(spec("flight", ProcessType::FlightControl, 20));
    s.addReady(low, 0);
    int run = s.pickNext(0);
    CHECK("low priority runs when alone", run == low);
    CHECK("no preemption without higher queue", !s.shouldPreempt(low));
    s.addReady(hi, 1);
    CHECK("arrival in Q0 preempts Q2 runner", s.shouldPreempt(low));
    s.preempted(low, 1);
    CHECK("preempted process is Ready again", pm2.find(low)->state == ProcessState::Ready);
    CHECK("preemption counted", s.preemptionCount() == 1);
    CHECK("flight dispatched next", s.pickNext(1) == hi);

    s.quantumExpired(hi, 3); s.pickNext(3); s.quantumExpired(hi, 7);
    CHECK("repeated expiry reaches Q2", pm2.find(hi)->currentQueue == 2);
    s.pickNext(7); s.quantumExpired(hi, 15);
    CHECK("Q2 is the lowest level (no further demotion)", pm2.find(hi)->currentQueue == 2);

    // starvation prevention: boost
    s.ageAndBoost(BOOST_INTERVAL);
    CHECK("priority boost moves queued processes to Q0", pm2.find(hi)->currentQueue == 0 || pm2.find(low)->currentQueue == 0);
    CHECK("boost counted", s.boostCount() == 1);

    // aging
    EventLog log3; ProcessManager pm3(log3); MLFQScheduler g(pm3, log3);
    int old = pm3.createProcess(spec("image", ProcessType::ImageProcessing, 9));
    g.addReady(old, 0);
    g.ageAndBoost(AGING_LIMIT + 1);
    CHECK("aging promotes a long-waiting process", pm3.find(old)->currentQueue == 1 && g.agingCount() == 1);

    // termination + waiting time
    pm3.accountWaiting(); pm3.accountWaiting();
    CHECK("waiting time counted for Ready process", pm3.find(old)->readyWaitTime == 2);
    g.remove(old); pm3.terminate(old, 30);
    CHECK("terminate removes from queues", g.readyCount() == 0 && pm3.find(old)->state == ProcessState::Terminated);
    CHECK("turnaround = finish - arrival", pm3.turnaroundTime(old) == 30);
    CHECK("Terminated cannot be revived", !pm3.changeState(old, ProcessState::Ready, 31));
    CHECK("log recorded events", log.countKind("DISPATCH") >= 1 && log.size() > 5);
    return TEST_SUMMARY();
}

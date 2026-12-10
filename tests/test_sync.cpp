// test_sync.cpp - Member 1 tests: mutex, semaphore, threads, deadlock prevention
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <thread>
#include <vector>
#include "../src/TelemetryManager.h"
#include "TestHelper.h"
using namespace artpm;

int main() {
    // watchdog: if a deadlock happens the test cannot hang forever
    std::atomic<bool> finished{false};
    std::thread watchdog([&finished] {
        for (int i = 0; i < 200 && !finished; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(50));
        if (!finished) { std::cout << "[FAIL] deadlock suspected (timeout)\n"; std::_Exit(1); }
    });

    EventLog log;
    SynchronizationManager sync(log);

    CHECK("channel starts free", sync.owner() == -1 && sync.semaphoreAvailable() == 1);
    sync.acquire(7, 0);
    CHECK("owner is recorded", sync.owner() == 7 && sync.mutexLocked() && sync.semaphoreAvailable() == 0);
    CHECK("non-owner cannot release", !sync.release(8, 0) && sync.owner() == 7);
    CHECK("owner releases", sync.release(7, 1) && sync.owner() == -1);

    // a second thread must wait while pid 1 owns the channel
    sync.acquire(1, 2);
    std::thread waiter([&sync] { sync.acquire(2, 3); sync.release(2, 4); });
    for (int i = 0; i < 100 && sync.waitingCount() == 0; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(5));
    CHECK("second request waits in the waiting list", sync.waitingCount() == 1 && sync.waitingList()[0] == 2);
    CHECK("owner unchanged while another waits", sync.owner() == 1);
    sync.release(1, 5);
    waiter.join();
    CHECK("waiter ran after release", sync.owner() == -1 && sync.acquisitions() == 3);

    // race-condition test: 8 threads x 200 rounds update one shared plain int
    int sharedCounter = 0;
    std::vector<std::thread> threads;
    for (int t = 0; t < 8; ++t)
        threads.emplace_back([&sync, &sharedCounter, t] {
            for (int i = 0; i < 200; ++i) {
                sync.acquire(100 + t, 0);
                ++sharedCounter;                 // not atomic: only safe because of mutual exclusion
                sync.release(100 + t, 0);
            }
        });
    for (auto& th : threads) th.join();
    CHECK("no lost updates (1600 expected)", sharedCounter == 1600);
    CHECK("no mutual-exclusion violation recorded", sync.violations() == 0);
    CHECK("all threads finished: no deadlock", sync.owner() == -1 && sync.waitingCount() == 0);

    // TelemetryManager with real worker threads
    EventLog log2;
    TelemetryManager tel(log2, 200);
    for (int pid = 1; pid <= 6; ++pid) tel.submit(pid, 2);
    std::vector<int> done;
    for (int i = 0; i < 400 && done.size() < 6; ++i) {
        for (int pid : tel.collectFinished()) done.push_back(pid);
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    CHECK("all 6 concurrent requests completed", done.size() == 6);
    tel.shutdown();
    CHECK("shutdown leaves no pending request", tel.pendingRequests() == 0);

    // log check: ACQUIRE and RELEASE strictly alternate (only one owner at a time)
    bool alternating = true; int depth = 0;
    for (const auto& e : log2.snapshot()) {
        if (e.kind == "CH_ACQUIRE") { if (++depth > 1) alternating = false; }
        if (e.kind == "CH_RELEASE") { if (--depth < 0) alternating = false; }
    }
    CHECK("log shows exclusive channel use", alternating && depth == 0);
    CHECK("sync log has wait events", log2.countKind("CH_WAIT") == 6 && log2.countKind("CH_RELEASE") == 6);
    CHECK("no violations in telemetry manager", tel.sync().violations() == 0);

    finished = true;
    watchdog.join();
    return TEST_SUMMARY();
}

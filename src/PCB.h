// PCB.h - Process Control Block (MEMBER 1)
// One PCB holds everything the OS knows about one process.
#pragma once
#include <string>
#include "Common.h"

namespace artpm {

struct PCB {
    // identity
    int         pid = 0;                       // 4 bytes, unique, never reused
    std::string name;
    ProcessType type = ProcessType::Navigation;
    ProcessState state = ProcessState::New;

    // CPU requirements (all times are in simulated ticks)
    int arrivalTime = 0;
    int burstTime = 1;                         // total CPU needed
    int remainingTime = 1;
    int priority = 1;                          // starting queue (0..2)

    // MLFQ bookkeeping
    int currentQueue = 1;                      // queue level now (0..2)
    int quantumUsed = 0;                       // ticks used in current quantum
    int readySince = 0;                        // tick when it entered Ready (for aging)

    // memory requirement
    int numPages = 1;                          // size of virtual address space in 4 KB pages
    int pageFaults = 0;

    // telemetry (I/O) behaviour: every N CPU ticks it asks for the shared channel
    int telemetryEvery = 0;                    // 0 = never
    int telemetryDuration = 0;                 // ticks the channel is held
    int cpuSinceTelemetry = 0;
    int waitTicksLeft = 0;                     // remaining ticks in Waiting (I/O or page fault)

    // statistics
    int firstRunTime = -1;
    int finishTime = -1;
    int readyWaitTime = 0;                     // ticks spent in Ready queue
    int blockedTime = 0;                       // ticks spent in Waiting
    int timesDispatched = 0;
};

}  // namespace artpm

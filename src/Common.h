// Common.h - shared enums and constants for the whole ART-PM project (SHARED FILE)
#pragma once
#include <string>

namespace artpm {

enum class ProcessState { New, Ready, Running, Waiting, Terminated };
enum class ProcessType  { FlightControl, Navigation, ImageProcessing };

// ---- MLFQ settings (Q0 = highest priority) ----
const int NUM_QUEUES = 3;
const int TIME_QUANTUM[NUM_QUEUES] = {2, 4, 8};  // ticks per queue level
const int BOOST_INTERVAL = 60;                   // every 60 ticks all processes go back to Q0
const int AGING_LIMIT = 25;                      // waited this long in Ready -> promote one level
const int CONTEXT_SWITCH_COST = 1;               // CPU ticks lost on every context switch

// ---- Memory settings ----
const int TOTAL_RAM_MB = 128;
const int PAGE_SIZE_KB = 4;
const int TOTAL_FRAMES = TOTAL_RAM_MB * 1024 / PAGE_SIZE_KB;  // 32768 frames
const int PAGE_FAULT_PENALTY = 3;                // ticks a process waits for a page from "disk"

inline std::string toString(ProcessState s) {
    switch (s) {
        case ProcessState::New:        return "New";
        case ProcessState::Ready:      return "Ready";
        case ProcessState::Running:    return "Running";
        case ProcessState::Waiting:    return "Waiting";
        case ProcessState::Terminated: return "Terminated";
    }
    return "Unknown";
}

inline std::string toString(ProcessType t) {
    switch (t) {
        case ProcessType::FlightControl:   return "FlightControl";
        case ProcessType::Navigation:      return "Navigation";
        case ProcessType::ImageProcessing: return "ImageProcessing";
    }
    return "Unknown";
}

// The queue a process type starts in by default.
inline int defaultQueueFor(ProcessType t) {
    switch (t) {
        case ProcessType::FlightControl: return 0;
        case ProcessType::Navigation:    return 1;
        default:                         return 2;
    }
}

}  // namespace artpm

#include "Workloads.h"

namespace artpm {

static ProcessSpec make(const char* name, ProcessType type, int arrival, int burst, int pages,
                        int telemetryEvery, int telemetryDuration) {
    ProcessSpec s;
    s.name = name; s.type = type; s.arrivalTime = arrival; s.burstTime = burst;
    s.numPages = pages; s.telemetryEvery = telemetryEvery; s.telemetryDuration = telemetryDuration;
    return s;
}

std::vector<ProcessSpec> droneWorkload() {
    using T = ProcessType;
    std::vector<ProcessSpec> w;
    // Low priority: image recognition, 14000 pages = ~55 MB each (4 of them exceed 128 MB)
    w.push_back(make("Image-Recog-1", T::ImageProcessing, 0, 120, 14000, 40, 4));
    w.push_back(make("Image-Recog-2", T::ImageProcessing, 2, 120, 14000, 40, 4));
    w.push_back(make("Image-Recog-3", T::ImageProcessing, 4, 120, 14000, 40, 4));
    w.push_back(make("Image-Recog-4", T::ImageProcessing, 6, 120, 14000, 40, 4));
    // Medium priority: navigation
    w.push_back(make("Nav-Route-1", T::Navigation, 10, 40, 800, 10, 3));
    w.push_back(make("Nav-Route-2", T::Navigation, 30, 40, 800, 10, 3));
    w.push_back(make("Nav-Route-3", T::Navigation, 60, 40, 800, 10, 3));
    w.push_back(make("Nav-Route-4", T::Navigation, 90, 40, 800, 10, 3));
    // High priority: flight control (obstacle avoidance), short bursts
    w.push_back(make("Flight-Avoid-1", T::FlightControl, 20, 12, 200, 4, 2));
    w.push_back(make("Flight-Avoid-2", T::FlightControl, 50, 12, 200, 4, 2));
    w.push_back(make("Flight-Avoid-3", T::FlightControl, 80, 12, 200, 4, 2));
    w.push_back(make("Flight-Avoid-4", T::FlightControl, 110, 12, 200, 4, 2));
    w.push_back(make("Flight-Avoid-5", T::FlightControl, 140, 12, 200, 4, 2));
    w.push_back(make("Flight-Avoid-6", T::FlightControl, 170, 12, 200, 4, 2));
    return w;
}

std::vector<ProcessSpec> smallWorkload() {
    using T = ProcessType;
    std::vector<ProcessSpec> w;
    w.push_back(make("Image-Small", T::ImageProcessing, 0, 30, 3000, 10, 2));
    w.push_back(make("Image-Small-2", T::ImageProcessing, 1, 30, 3000, 0, 0));
    w.push_back(make("Nav-Small", T::Navigation, 3, 10, 300, 5, 2));
    w.push_back(make("Flight-Small", T::FlightControl, 5, 6, 100, 3, 1));
    w.push_back(make("Flight-Small-2", T::FlightControl, 12, 6, 100, 3, 1));
    return w;
}

}  // namespace artpm

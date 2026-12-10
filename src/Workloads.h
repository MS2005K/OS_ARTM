// Workloads.h - sample drone workloads (MEMBER 3)
#pragma once
#include <vector>
#include "ProcessManager.h"

namespace artpm {
std::vector<ProcessSpec> droneWorkload();   // 4 image + 4 navigation + 6 flight-control processes
std::vector<ProcessSpec> smallWorkload();   // 5 short processes, used by quick tests
}

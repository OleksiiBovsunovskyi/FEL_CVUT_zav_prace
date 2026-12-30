module;

#include <chrono>

module CpuTimings;

import Metrics;

void CpuTimings::start() {
    intervalStart_ = Clock::now();
}

void CpuTimings::mark(CpuTiming metric) {
    const Clock::time_point now = Clock::now();
    Metrics::get().current().cpu.*metric +=
        std::chrono::duration<float, std::milli>(now - intervalStart_).count();
    intervalStart_ = now;
}

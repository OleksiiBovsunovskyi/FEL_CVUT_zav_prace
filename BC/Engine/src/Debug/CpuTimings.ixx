module;

#include <chrono>

export module CpuTimings;

export import Metrics;

/**
 * CPU time between consecutive marks on one thread.
 */
export class CpuTimings {
public:
    /// Opens the chain of marks;
    void start();

    /**
     * Closes the interval that began at the previous mark and opens the next one.
     * @param metric CpuMetrics field the interval is added to
     */
    void mark(CpuTiming metric);

private:
    using Clock = std::chrono::steady_clock;

    Clock::time_point intervalStart_{};
};

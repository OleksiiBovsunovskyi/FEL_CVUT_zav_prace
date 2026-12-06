module;

#include <cstdint>
#include <string>
#include <utility>
#include <iostream>
#include <chrono>
#include <source_location>
#include <format>
export module Logger;

constexpr std::string_view RESET  = "\033[0m";
constexpr std::string_view WHITE  = "\033[37m";
constexpr std::string_view YELLOW = "\033[33m";
constexpr std::string_view RED    = "\033[31m";

/**
 * Converts some types that don't define std::string() operator to string
 */
template <typename T>
std::string toString(T&& v) {
    using U = std::remove_cvref_t<T>;
    if constexpr (std::same_as<U, char>)         return std::string(1, v);
    else if constexpr (std::is_arithmetic_v<U>)  return std::to_string(v);
    else                                         return std::string(std::forward<T>(v));
}

export template <typename... Args>
[[nodiscard]] std::string makeString(Args&&... args) {
    std::string result;
    ((result += toString(std::forward<Args>(args))), ...);
    return result;
}

/// @return "File.cpp:123" from the location's path and line.
std::string sourceTag(const std::source_location& loc) {
    const std::string_view path{loc.file_name()};
    const size_t start = path.find_last_of("/\\");
    return std::format("{}:{}",
                       start == std::string_view::npos ? path
                                                       : path.substr(start + 1),
                       loc.line());
}

std::string getCurrentTime() {
    const auto now = std::chrono::system_clock::now();
    auto time = std::chrono::floor<std::chrono::milliseconds>(now);
    return std::format("{:%H:%M:%S}", time);
}

export void logMessage(const std::string& message,
    const std::source_location loc = std::source_location::current())
{
    std::cout << WHITE
              << "[" << getCurrentTime() << "] "
              << "[" << sourceTag(loc) << "] "
              << message
              << RESET << std::endl;
}

/**
 * Logs the time spent in consecutive phases of one longer operation.
 * Each LapTimer::lap() logs the time since the previous lap and since construction.
 */
export class LapTimer {
public:
    explicit LapTimer(std::string operation)
        : operation_(std::move(operation)), start_(Clock::now()), lapStart_(start_) {}

    /** @param phase name of the phase that just finished */
    void lap(const std::string& phase,
             const std::source_location loc = std::source_location::current()) {
        const Clock::time_point now = Clock::now();
        logMessage(std::format("{}: {} took {} ms ({} ms total)", operation_, phase,
                               millisecondsBetween(lapStart_, now),
                               millisecondsBetween(start_, now)),
                   loc);
        lapStart_ = now;
    }

private:
    using Clock = std::chrono::steady_clock;

    static int64_t millisecondsBetween(Clock::time_point from, Clock::time_point to) {
        return std::chrono::duration_cast<std::chrono::milliseconds>(to - from).count();
    }

    std::string operation_;
    Clock::time_point start_;
    Clock::time_point lapStart_;
};

export void logWarning(const std::string& message,
    const std::source_location loc = std::source_location::current())
{
    std::cerr << YELLOW
              << "[" << getCurrentTime() << "] "
              << "[" << sourceTag(loc) << "] "
              << "Warning: " << message
              << RESET << "\n";
}

export void logError(const std::string& message,
    const std::source_location loc = std::source_location::current())
{
    std::cerr << RED
              << "[" << getCurrentTime() << "] "
              << "[" << sourceTag(loc) << "] "
              << "Error: " << message
              << RESET << "\n";
}


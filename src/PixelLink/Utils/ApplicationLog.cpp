#include <atomic>
#include <cstdint>
#include <ctime>
#include <exception>
#include <format>
#include <fstream>
#include <mutex>
#include <stdexcept>
#include <string>
#ifdef _WIN32
#include <process.h>
#else
#include <unistd.h>
#endif

#include <PixelLink/Utils/ApplicationLog.hpp>
#include <PixelLink/Utils/Logger.hpp>

#include <spdlog/details/log_msg.h>
#include <spdlog/sinks/base_sink.h>

namespace PixelLink::Utils {
namespace {
constexpr auto FILE_PATTERN = "[%l %Y-%m-%d %H:%M:%S:%e] %v";
std::atomic<std::uint64_t> nextRun{0};

std::uint64_t ProcessID() noexcept {
#ifdef _WIN32
    return static_cast<std::uint64_t>(_getpid());
#else
    return static_cast<std::uint64_t>(getpid());
#endif
}

std::string Timestamp(const std::chrono::system_clock::time_point value, const bool filename) {
    const auto seconds = std::chrono::floor<std::chrono::seconds>(value);
    const auto milliseconds = std::chrono::duration_cast<std::chrono::milliseconds>(value - seconds).count();
    const auto clockTime = std::chrono::system_clock::to_time_t(seconds);
    std::tm local{};
#ifdef _WIN32
    if (localtime_s(&local, &clockTime) != 0) {
#else
    if (localtime_r(&clockTime, &local) == nullptr) {
#endif
        throw std::runtime_error("Could not format application log time");
    }
    const char separator = filename ? '-' : ':';
    return std::format("{:04}-{:02}-{:02} {:02}{}{:02}{}{:02}.{:03}",
        local.tm_year + 1900, local.tm_mon + 1, local.tm_mday,
        local.tm_hour, separator, local.tm_min, separator, local.tm_sec, milliseconds);
}

std::string UTF8(const std::filesystem::path& path) {
    const auto value = path.u8string();
    return {reinterpret_cast<const char*>(value.data()), value.size()};
}

std::filesystem::path RunPath(const std::filesystem::path& directory,
                              const std::chrono::system_clock::time_point startedAt) {
    for (;;) {
        const auto id = nextRun.fetch_add(1, std::memory_order_relaxed) + 1;
        const auto candidate = directory / std::format("[{}] PixelLink-p{}-r{}.log",
            Timestamp(startedAt, true), ProcessID(), id);
        if (!std::filesystem::exists(candidate)) return candidate;
    }
}

// std::ofstream opens a native filesystem::path, including Windows Unicode
// paths, independently of spdlog's optional SPDLOG_WCHAR_FILENAMES ABI switch.
class NativePathFileSink final : public spdlog::sinks::base_sink<std::mutex> {
public:
    explicit NativePathFileSink(const std::filesystem::path& path)
        : file_(path, std::ios::binary | std::ios::app) {
        if (!file_) throw std::runtime_error("Could not open application run log: " + UTF8(path));
    }
private:
    std::ofstream file_;
    void sink_it_(const spdlog::details::log_msg& message) override {
        spdlog::memory_buf_t formatted;
        formatter_->format(message, formatted);
        file_.write(formatted.data(), static_cast<std::streamsize>(formatted.size()));
        if (!file_) throw std::runtime_error("Could not write application run log");
    }
    void flush_() override {
        file_.flush();
        if (!file_) throw std::runtime_error("Could not flush application run log");
    }
};

// Lifecycle records keep every file self-describing even when the user selects
// a stricter environment level. Other log records use the normal logger filter.
void RequiredRecord(spdlog::logger& logger, const spdlog::level::level_enum level,
                    const std::string& message) {
    const spdlog::details::log_msg record{logger.name(), level, message};
    for (const auto& sink : logger.sinks()) sink->log(record);
    logger.flush();
}
}

ApplicationLog::ApplicationLog(const std::filesystem::path& directory)
    : startedAt_(std::chrono::system_clock::now()), startedSteady_(std::chrono::steady_clock::now()),
      previousLogger_(spdlog::default_logger()), uncaughtAtStart_(std::uncaught_exceptions()) {
    try {
        std::filesystem::create_directories(directory);
        path_ = RunPath(directory, startedAt_);
        auto file = std::make_shared<NativePathFileSink>(path_);
        file->set_pattern(FILE_PATTERN);
        InitializeLogger("PixelLink");
        logger_ = spdlog::default_logger();
        logger_->sinks().push_back(std::move(file));
        logger_->flush_on(spdlog::level::err);
        const auto level = spdlog::level::to_string_view(logger_->level());
        RequiredRecord(*logger_, spdlog::level::info, std::format(
            "Application started: start_time={}; pid={}; level={}; log_file={}",
            Timestamp(startedAt_, false), ProcessID(), std::string(level.data(), level.size()), UTF8(path_)));
    } catch (...) {
        if (logger_ && spdlog::default_logger_raw() == logger_.get()) ShutdownLogger();
        if (previousLogger_) spdlog::set_default_logger(previousLogger_);
        throw;
    }
}

ApplicationLog::~ApplicationLog() noexcept { Finish(); }

void ApplicationLog::Fail(const std::string_view message) noexcept {
    if (exitCode_ == 0) exitCode_ = 1;
    if (finished_ || !logger_) return;
    try {
        RequiredRecord(*logger_, spdlog::level::err, "Application failure: " + std::string(message));
    } catch (...) {}
}

void ApplicationLog::Finish() noexcept {
    if (finished_) return;
    if (std::uncaught_exceptions() > uncaughtAtStart_)
        Fail("application scope exited during exception unwinding");
    finished_ = true;
    if (!logger_) return;
    try {
        const auto stoppedAt = std::chrono::system_clock::now();
        const double duration = std::chrono::duration<double>(std::chrono::steady_clock::now() - startedSteady_).count();
        RequiredRecord(*logger_, spdlog::level::info, std::format(
            "Application stopped: start_time={}; stop_time={}; duration_seconds={:.3f}; exit_code={}",
            Timestamp(startedAt_, false), Timestamp(stoppedAt, false), duration, exitCode_));
    } catch (...) {}
    try {
        logger_->flush();
        if (spdlog::default_logger_raw() == logger_.get()) {
            ShutdownLogger();
            if (previousLogger_) spdlog::set_default_logger(previousLogger_);
        }
    } catch (...) {}
    logger_.reset(); previousLogger_.reset();
}
} // namespace PixelLink::Utils

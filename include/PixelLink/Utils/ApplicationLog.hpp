#pragma once

#include <chrono>
#include <filesystem>
#include <memory>
#include <string_view>

namespace spdlog { class logger; }

namespace PixelLink::Utils {

// Own this scope on the main thread, outside the Application lifetime, so core
// and window teardown are included in the final record. Ordinary components
// continue to use GetLogger(). A previous process logger is restored on exit.
class ApplicationLog {
public:
    explicit ApplicationLog(const std::filesystem::path& directory);
    ~ApplicationLog() noexcept;
    ApplicationLog(const ApplicationLog&) = delete;
    ApplicationLog& operator=(const ApplicationLog&) = delete;
    ApplicationLog(ApplicationLog&&) = delete;
    ApplicationLog& operator=(ApplicationLog&&) = delete;

    [[nodiscard]] const std::filesystem::path& Path() const noexcept { return path_; }
    void SetExitCode(int exitCode) noexcept { exitCode_ = exitCode; }
    // Use inside a catch block whose exception will not escape this scope.
    // Failure and lifecycle records are retained even at SPDLOG_LEVEL=off.
    void Fail(std::string_view message) noexcept;
    // Optional explicit completion; the destructor calls it if needed.
    void Finish() noexcept;

private:
    std::chrono::system_clock::time_point startedAt_;
    std::chrono::steady_clock::time_point startedSteady_;
    std::filesystem::path path_;
    std::shared_ptr<spdlog::logger> logger_;
    std::shared_ptr<spdlog::logger> previousLogger_;
    int uncaughtAtStart_ = 0;
    int exitCode_ = 0;
    bool finished_ = false;
};

} // namespace PixelLink::Utils
